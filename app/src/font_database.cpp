// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "font_database.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string_view>
#include <unistd.h>

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H

#include "base/paths.h"

namespace fm {

namespace {

// A name comes once for each language the file gives it in.
std::string englishString(FcPattern* pattern, const char* object, const char* languageObject)
{
    std::string first;
    FcChar8* value = nullptr;
    for (int i = 0; FcPatternGetString(pattern, object, i, &value) == FcResultMatch; ++i) {
        FcChar8* language = nullptr;
        if (FcPatternGetString(pattern, languageObject, i, &language) == FcResultMatch
            && std::string_view(reinterpret_cast<const char*>(language)) == "en")
            return reinterpret_cast<const char*>(value);
        if (i == 0)
            first = reinterpret_cast<const char*>(value);
    }
    return first;
}

FT_Library freeType()
{
    static FT_Library library = [] {
        FT_Library created = nullptr;
        return FT_Init_FreeType(&created) == 0 ? created : nullptr;
    }();
    return library;
}

// The OS/2 family class, which is how a font says what it is for.
Category categoryOfFile(const std::string& path)
{
    FT_Library library = freeType();
    if (!library)
        return Category::Other;
    FT_Face face = nullptr;
    if (FT_New_Face(library, path.c_str(), 0, &face) != 0)
        return Category::Other;
    int familyClass = 0;
    if (auto* table = static_cast<TT_OS2*>(FT_Get_Sfnt_Table(face, ft_sfnt_os2)))
        familyClass = table->sFamilyClass >> 8;
    FT_Done_Face(face);

    // 1-5 oldstyle to slab, 7 freeform: serifs; 8 sans serif; 9 ornaments and
    // 10 scripts; 12 symbolic.
    switch (familyClass) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 7:
        return Category::Serif;
    case 8:
        return Category::SansSerif;
    case 9:
        return Category::Display;
    case 10:
        return Category::Script;
    case 12:
        return Category::Symbol;
    default:
        return Category::Other;
    }
}

std::string lowercased(const std::string& text)
{
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char character) { return char(std::tolower(character)); });
    return result;
}

bool under(const std::string& path, const std::string& directory)
{
    if (directory.empty())
        return false;
    return path.size() > directory.size() && path.compare(0, directory.size(), directory) == 0
           && path[directory.size()] == '/';
}

std::string homeFontDirectory()
{
    const std::string home = base::paths::home();
    return home.empty() ? std::string() : home + "/.fonts";
}

} // namespace

const char* categoryName(Category category)
{
    switch (category) {
    case Category::SansSerif:
        return "Sans Serif";
    case Category::Serif:
        return "Serif";
    case Category::Display:
        return "Display";
    case Category::Script:
        return "Script";
    case Category::Symbol:
        return "Symbol";
    case Category::Other:
        break;
    }
    return "Other";
}

const std::vector<Category>& allCategories()
{
    static const std::vector<Category> categories = {Category::SansSerif, Category::Serif, Category::Display,
                                                     Category::Script, Category::Symbol, Category::Other};
    return categories;
}

std::string userFontDirectory()
{
    return base::paths::dataHome() + "/fonts";
}

std::string systemFontDirectory()
{
    return "/usr/share/fonts";
}

FontLocation locateFontFile(const std::string& path)
{
    FontLocation location;
    if (path.empty())
        return location;
    if (under(path, userFontDirectory()) || under(path, homeFontDirectory()))
        location.user = true;
    if (under(path, systemFontDirectory()) || under(path, "/usr/local/share/fonts"))
        location.system = true;
    if (location.user)
        location.removable = access(path.c_str(), W_OK) == 0;
    else if (location.system)
        location.removable = access(path.c_str(), W_OK) == 0;
    return location;
}

std::string directoryNameForFamily(const std::string& family)
{
    std::string name;
    name.reserve(family.size());
    for (char character : family) {
        if (character == '/' || character == '\\' || character == ':' || unsigned(character) < 0x20)
            name += '_';
        else
            name += character;
    }
    // A name that would hide the folder or sit at the filesystem root.
    while (!name.empty() && (name.front() == '.' || name.front() == ' '))
        name.erase(name.begin());
    while (!name.empty() && (name.back() == ' ' || name.back() == '.'))
        name.pop_back();
    if (name.empty())
        name = "Untitled";
    return name;
}

bool Family::anyUser() const
{
    return std::any_of(files.begin(), files.end(), [](const FileRef& file) { return file.user; });
}

bool Family::anySystem() const
{
    return std::any_of(files.begin(), files.end(), [](const FileRef& file) { return file.system; });
}

namespace {
bool endsWithCi(const std::string& s, const char* ext)
{
    const std::string lower = lowercased(s);
    const size_t n = std::strlen(ext);
    return lower.size() >= n && lower.compare(lower.size() - n, n, ext) == 0;
}
} // namespace

bool Family::anyTtf() const
{
    return std::any_of(files.begin(), files.end(), [](const FileRef& f) { return endsWithCi(f.path, ".ttf"); });
}

bool Family::anyOtf() const
{
    return std::any_of(files.begin(), files.end(), [](const FileRef& f) { return endsWithCi(f.path, ".otf"); });
}

bool Family::anyTtc() const
{
    return std::any_of(files.begin(), files.end(),
                       [](const FileRef& f) { return endsWithCi(f.path, ".ttc") || endsWithCi(f.path, ".otc"); });
}

std::string Family::fileOf(const FaceRef& face) const
{
    return face.file;
}

void Database::scan()
{
    m_families.clear();

    FcConfig* config = FcInitLoadConfigAndFonts();
    if (!config)
        return;

    FcPattern* pattern = FcPatternCreate();
    FcObjectSet* objects = FcObjectSetBuild(FC_FAMILY, FC_FAMILYLANG, FC_STYLE, FC_STYLELANG, FC_FILE, FC_INDEX,
                                            FC_WEIGHT, FC_SLANT, FC_SPACING, FC_POSTSCRIPT_NAME, FC_FONTVERSION,
                                            nullptr);
    FcFontSet* fonts = FcFontList(config, pattern, objects);
    FcObjectSetDestroy(objects);
    FcPatternDestroy(pattern);

    if (fonts) {
        std::map<std::string, size_t> index;
        for (int i = 0; i < fonts->nfont; ++i) {
            FcPattern* entry = fonts->fonts[i];
            FcChar8* file = nullptr;
            if (FcPatternGetString(entry, FC_FILE, 0, &file) != FcResultMatch)
                continue;
            std::string familyName = englishString(entry, FC_FAMILY, FC_FAMILYLANG);
            if (familyName.empty())
                continue;

            FaceRef face;
            face.file = reinterpret_cast<const char*>(file);
            FcPatternGetInteger(entry, FC_INDEX, 0, &face.index);
            face.style = englishString(entry, FC_STYLE, FC_STYLELANG);
            if (face.style.empty())
                face.style = "Regular";
            FcChar8* postScript = nullptr;
            if (FcPatternGetString(entry, FC_POSTSCRIPT_NAME, 0, &postScript) == FcResultMatch)
                face.postScriptName = reinterpret_cast<const char*>(postScript);
            FcPatternGetInteger(entry, FC_FONTVERSION, 0, &face.revision);

            double weight = FC_WEIGHT_REGULAR;
            FcPatternGetDouble(entry, FC_WEIGHT, 0, &weight);
            face.weight = int(std::lround(FcWeightToOpenTypeDouble(weight)));
            int slant = FC_SLANT_ROMAN;
            FcPatternGetInteger(entry, FC_SLANT, 0, &slant);
            face.italic = slant != FC_SLANT_ROMAN;
            int spacing = FC_PROPORTIONAL;
            FcPatternGetInteger(entry, FC_SPACING, 0, &spacing);

            auto inserted = index.emplace(familyName, m_families.size());
            if (inserted.second) {
                Family family;
                family.name = familyName;
                m_families.push_back(std::move(family));
            }
            Family& family = m_families[inserted.first->second];

            if (spacing >= FC_MONO)
                family.monospace = true;

            auto existing = std::find_if(family.faces.begin(), family.faces.end(), [&](const FaceRef& other) {
                return other.file == face.file && other.index == face.index;
            });
            if (existing == family.faces.end())
                family.faces.push_back(face);

            auto fileRef = std::find_if(family.files.begin(), family.files.end(),
                                        [&](const FileRef& other) { return other.path == face.file; });
            if (fileRef == family.files.end()) {
                FontLocation location = locateFontFile(face.file);
                FileRef reference;
                reference.path = face.file;
                reference.user = location.user;
                reference.system = location.system;
                reference.removable = location.removable;
                family.files.push_back(std::move(reference));
                fileRef = std::prev(family.files.end());
            }
            if (std::none_of(fileRef->faces.begin(), fileRef->faces.end(),
                             [&](const FaceRef& other) { return other.index == face.index; }))
                fileRef->faces.push_back(face);
        }
        FcFontSetDestroy(fonts);
    }
    FcConfigDestroy(config);

    // Upright faces first, by weight; then the italic ones the same way.
    for (Family& family : m_families) {
        std::stable_sort(family.faces.begin(), family.faces.end(), [](const FaceRef& left, const FaceRef& right) {
            if (left.italic != right.italic)
                return !left.italic;
            if (left.weight != right.weight)
                return left.weight < right.weight;
            return left.style < right.style;
        });

        int best = 0;
        int bestDistance = -1;
        for (size_t i = 0; i < family.faces.size(); ++i) {
            const int distance = std::abs(family.faces[i].weight - 400) + (family.faces[i].italic ? 1000 : 0);
            if (bestDistance < 0 || distance < bestDistance) {
                best = int(i);
                bestDistance = distance;
            }
        }
        family.defaultFace = best;
        classify(family);
    }

    std::sort(m_families.begin(), m_families.end(), [](const Family& left, const Family& right) {
        return lowercased(left.name) < lowercased(right.name);
    });
}

void Database::classify(Family& family)
{
    // The class of the file the default face comes from, unless the family
    // says it is fixed pitch, which the sidebar groups apart.
    if (!family.faces.empty()) {
        const FaceRef& face = family.faces[size_t(family.defaultFace)];
        family.category = categoryOfFile(face.file);
    }
}

const Family* Database::find(const std::string& name) const
{
    const std::string wanted = lowercased(name);
    for (const Family& family : m_families) {
        if (lowercased(family.name) == wanted)
            return &family;
    }
    return nullptr;
}

const std::vector<ui::FontFace>& Database::facesOf(const std::string& file)
{
    auto found = m_facesByFile.find(file);
    if (found == m_facesByFile.end())
        found = m_facesByFile.emplace(file, ui::readFontFaces(file)).first;
    return found->second;
}

namespace {

const ui::FontFace* faceIn(const std::vector<ui::FontFace>& faces, const FaceRef& wanted)
{
    for (const ui::FontFace& face : faces) {
        if (!wanted.postScriptName.empty() && face.postScriptName == wanted.postScriptName)
            return &face;
        if (face.index == wanted.index)
            return &face;
    }
    return faces.empty() ? nullptr : &faces.front();
}

} // namespace

std::string Database::sampleCharacters(const Family& family, char32_t first, char32_t last, int limit)
{
    if (family.faces.empty())
        return {};
    const FaceRef& reference = family.face(family.defaultFace);
    const std::vector<ui::FontFace>& faces = facesOf(reference.file);
    const ui::FontFace* face = faceIn(faces, reference);
    return face ? face->characters(first, last, limit) : std::string();
}

std::size_t Database::glyphCount(const Family& family)
{
    if (family.faces.empty())
        return 0;
    const FaceRef& reference = family.face(family.defaultFace);
    const std::vector<ui::FontFace>& faces = facesOf(reference.file);
    const ui::FontFace* face = faceIn(faces, reference);
    if (!face)
        return 0;
    std::size_t count = 0;
    for (const auto& [start, end] : face->coverage)
        count += std::size_t(end - start) + 1;
    return count;
}

} // namespace fm
