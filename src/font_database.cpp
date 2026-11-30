// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "font_database.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string_view>
#include <unistd.h>

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SFNT_NAMES_H
#include FT_TRUETYPE_IDS_H
#include FT_TRUETYPE_TABLES_H
#include <hb.h>
#include <hb-ft.h>
#include <hb-ot.h>

#include "base/paths.h"
#include "base/settings.h"
#include "base/strings.h"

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

std::string lowercased(const std::string& text);

// The OS/2 family class and PANOSE, which are how a font says what it is for.
Category categoryOfFile(const std::string& path, const std::string& familyName)
{
    FT_Library library = freeType();
    if (!library)
        return Category::Other;
    FT_Face face = nullptr;
    if (FT_New_Face(library, path.c_str(), 0, &face) != 0)
        return Category::Other;

    int familyClass = 0;
    int panoseFamily = 0;
    int panoseSerif = 0;
    if (auto* table = static_cast<TT_OS2*>(FT_Get_Sfnt_Table(face, ft_sfnt_os2))) {
        familyClass = table->sFamilyClass >> 8;
        panoseFamily = table->panose[0];
        panoseSerif = table->panose[1];
    }
    FT_Done_Face(face);

    // OS/2 sFamilyClass (high byte): 1-5 are Oldstyle..Slab serifs, 6 is
    // reserved, 7 is Freeform serif, 8 Sans Serif, 9 Ornamentals, 10 Script,
    // 11 reserved, 12 Symbolic.
    if (familyClass >= 1 && familyClass <= 5)
        return Category::Serif;
    switch (familyClass) {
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
        break;
    }

    // Most fonts leave sFamilyClass at 0, but PANOSE in the same table is
    // usually filled in.
    switch (panoseFamily) {
    case 2: // Latin Text
        if (panoseSerif >= 2 && panoseSerif <= 10)
            return Category::Serif;
        if (panoseSerif >= 11 && panoseSerif <= 15)
            return Category::SansSerif;
        break;
    case 3: // Latin Hand Written
        return Category::HandWritten;
    case 4: // Latin Decorative
        return Category::Display;
    case 5: // Latin Symbol
        return Category::Symbol;
    default:
        break;
    }

    // Last resort: the family name.
    const std::string name = lowercased(familyName);
    const auto has = [&name](const char* word) { return name.find(word) != std::string::npos; };
    if (has("hand") || has("cursive") || has("handwriting"))
        return Category::HandWritten;
    if (has("script"))
        return Category::Script;
    if (has("symbol") || has("emoji") || has("dingbat"))
        return Category::Symbol;
    if (has("display") || has("decor"))
        return Category::Display;
    if (has("sans"))
        return Category::SansSerif;
    if (has("serif"))
        return Category::Serif;
    return Category::Other;
}

bool isVariableFile(const std::string& path, int index)
{
    FT_Library library = freeType();
    if (!library)
        return false;
    FT_Face face = nullptr;
    if (FT_New_Face(library, path.c_str(), FT_Long(index & 0xFFFF), &face) != 0 || !face)
        return false;
    FT_ULong length = 0;
    const bool variable =
        FT_Load_Sfnt_Table(face, FT_MAKE_TAG('f', 'v', 'a', 'r'), 0, nullptr, &length) == 0
        && length > 0;
    FT_Done_Face(face);
    return variable;
}

std::string lowercased(const std::string& text);

std::string configFilePath()
{
    return cutefish::base::paths::cutefishConfig("font-manager");
}

std::string familyKey(const std::string& family)
{
    std::string key = lowercased(family);
    std::replace(key.begin(), key.end(), '/', '_');
    return key;
}

const char* licenseGroupKey(LicenseGroup group)
{
    switch (group) {
    case LicenseGroup::Personal: return "personal";
    case LicenseGroup::Commercial: return "commercial";
    case LicenseGroup::OpenFont: return "openfont";
    case LicenseGroup::Unknown: break;
    }
    return "unknown";
}

LicenseGroup parseLicenseGroup(const std::string& value)
{
    if (value == "personal")
        return LicenseGroup::Personal;
    if (value == "commercial")
        return LicenseGroup::Commercial;
    if (value == "openfont")
        return LicenseGroup::OpenFont;
    return LicenseGroup::Unknown;
}

const char* categoryKey(Category category)
{
    switch (category) {
    case Category::SansSerif: return "sansserif";
    case Category::Serif: return "serif";
    case Category::Display: return "display";
    case Category::Script: return "script";
    case Category::Symbol: return "symbol";
    case Category::HandWritten: return "handwritten";
    case Category::Other: break;
    }
    return "other";
}

Category parseCategory(const std::string& value)
{
    if (value == "sansserif")
        return Category::SansSerif;
    if (value == "serif")
        return Category::Serif;
    if (value == "display")
        return Category::Display;
    if (value == "script")
        return Category::Script;
    if (value == "symbol")
        return Category::Symbol;
    if (value == "handwritten")
        return Category::HandWritten;
    return Category::Other;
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
    case Category::HandWritten:
        return "Hand Written";
    case Category::Other:
        break;
    }
    return "Other";
}

const std::vector<Category>& allCategories()
{
    static const std::vector<Category> categories = {Category::SansSerif, Category::Serif, Category::Display,
                                                     Category::Script, Category::Symbol, Category::HandWritten,
                                                     Category::Other};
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
    m_licenseOverrides.clear();
    m_categoryOverrides.clear();
    {
        cutefish::base::Settings settings(configFilePath());
        for (const std::string& key : settings.childKeys("LicenseOverrides"))
            m_licenseOverrides[key] =
                parseLicenseGroup(settings.stringValue("LicenseOverrides/" + key));
        for (const std::string& key : settings.childKeys("CategoryOverrides"))
            m_categoryOverrides[key] =
                parseCategory(settings.stringValue("CategoryOverrides/" + key));
    }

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
    if (family.faces.empty())
        return;
    const FaceRef& face = family.faces[size_t(family.defaultFace)];
    family.category = categoryOfFile(face.file, family.name);
    family.variable = isVariableFile(face.file, face.index);
    const FaceMetadata meta = readFaceMetadata(face.file, face.index);
    family.licenseGroup = classifyLicenseGroup(meta);

    const auto categoryOverride = m_categoryOverrides.find(familyKey(family.name));
    if (categoryOverride != m_categoryOverrides.end())
        family.category = categoryOverride->second;

    const auto override = m_licenseOverrides.find(familyKey(family.name));
    if (override != m_licenseOverrides.end())
        family.licenseGroup = override->second;
}

std::optional<LicenseGroup> Database::licenseOverride(const std::string& family) const
{
    const auto it = m_licenseOverrides.find(familyKey(family));
    if (it == m_licenseOverrides.end())
        return std::nullopt;
    return it->second;
}

void Database::setLicenseOverride(const std::string& family, LicenseGroup group)
{
    const std::string key = familyKey(family);
    m_licenseOverrides[key] = group;

    cutefish::base::Settings settings(configFilePath());
    settings.setValue("LicenseOverrides/" + key, licenseGroupKey(group));

    for (Family& entry : m_families) {
        if (familyKey(entry.name) == key)
            entry.licenseGroup = group;
    }
}

void Database::clearLicenseOverride(const std::string& family)
{
    const std::string key = familyKey(family);
    m_licenseOverrides.erase(key);

    cutefish::base::Settings settings(configFilePath());
    settings.remove("LicenseOverrides/" + key);

    for (Family& entry : m_families) {
        if (familyKey(entry.name) == key)
            classify(entry);
    }
}

std::optional<Category> Database::categoryOverride(const std::string& family) const
{
    const auto it = m_categoryOverrides.find(familyKey(family));
    if (it == m_categoryOverrides.end())
        return std::nullopt;
    return it->second;
}

void Database::setCategoryOverride(const std::string& family, Category category)
{
    const std::string key = familyKey(family);
    m_categoryOverrides[key] = category;

    cutefish::base::Settings settings(configFilePath());
    settings.setValue("CategoryOverrides/" + key, categoryKey(category));

    for (Family& entry : m_families) {
        if (familyKey(entry.name) == key)
            entry.category = category;
    }
}

void Database::clearCategoryOverride(const std::string& family)
{
    const std::string key = familyKey(family);
    m_categoryOverrides.erase(key);

    cutefish::base::Settings settings(configFilePath());
    settings.remove("CategoryOverrides/" + key);

    for (Family& entry : m_families) {
        if (familyKey(entry.name) == key)
            classify(entry);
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

namespace {

std::string decodeSfntString(const FT_SfntName& entry)
{
    if (!entry.string || entry.string_len == 0)
        return {};

    std::string out;
    const auto* bytes = entry.string;
    const FT_UInt len = entry.string_len;

    const bool utf16 = (entry.platform_id == TT_PLATFORM_MICROSOFT || entry.platform_id == TT_PLATFORM_APPLE_UNICODE);
    if (utf16) {
        out.reserve(len);
        for (FT_UInt i = 0; i + 1 < len; i += 2) {
            char32_t cp = (char32_t(bytes[i]) << 8) | char32_t(bytes[i + 1]);
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 3 < len) {
                const char32_t low = (char32_t(bytes[i + 2]) << 8) | char32_t(bytes[i + 3]);
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                    i += 2;
                }
            }
            if (cp != 0)
                base::strings::appendUtf8(out, cp);
        }
    } else {
        out.reserve(len);
        for (FT_UInt i = 0; i < len; ++i) {
            const unsigned char c = bytes[i];
            if (c != 0)
                base::strings::appendUtf8(out, char32_t(c));
        }
    }

    while (!out.empty() && (out.back() == ' ' || out.back() == '\t' || out.back() == '\r' || out.back() == '\n'))
        out.pop_back();
    size_t start = 0;
    while (start < out.size() && (out[start] == ' ' || out[start] == '\t' || out[start] == '\r' || out[start] == '\n'))
        ++start;
    if (start > 0)
        out.erase(0, start);
    return out;
}

std::string readSfntName(FT_Face face, FT_UShort nameId)
{
    const FT_UInt count = FT_Get_Sfnt_Name_Count(face);
    std::string fallback;
    for (FT_UInt i = 0; i < count; ++i) {
        FT_SfntName entry{};
        if (FT_Get_Sfnt_Name(face, i, &entry) != 0 || entry.name_id != nameId)
            continue;
        std::string decoded = decodeSfntString(entry);
        if (decoded.empty())
            continue;
        const bool isEnglish =
            (entry.platform_id == TT_PLATFORM_MICROSOFT && (entry.language_id == 0x0409 || (entry.language_id & 0xFF) == 0x09)) ||
            (entry.platform_id == TT_PLATFORM_MACINTOSH && entry.language_id == TT_MAC_LANGID_ENGLISH) ||
            (entry.platform_id == TT_PLATFORM_APPLE_UNICODE);
        if (isEnglish)
            return decoded;
        if (fallback.empty())
            fallback = std::move(decoded);
    }
    return fallback;
}

std::string openTypeFeatureName(hb_tag_t tag)
{
    const char s[5] = {
        char((tag >> 24) & 0xFF),
        char((tag >> 16) & 0xFF),
        char((tag >> 8) & 0xFF),
        char(tag & 0xFF),
        '\0',
    };
    const std::string_view sv(s, 4);

    if (sv == "aalt") return "Access All Alternates";
    if (sv == "abvf") return "Above-base Forms";
    if (sv == "abvm") return "Above-base Mark Positioning";
    if (sv == "abvs") return "Above-base Substitutions";
    if (sv == "afrc") return "Alternative Fractions";
    if (sv == "akhn") return "Akhands";
    if (sv == "blwf") return "Below-base Forms";
    if (sv == "blwm") return "Below-base Mark Positioning";
    if (sv == "blws") return "Below-base Substitutions";
    if (sv == "c2pc") return "Petite Capitals From Capitals";
    if (sv == "c2sc") return "Small Capitals From Capitals";
    if (sv == "calt") return "Contextual Alternates";
    if (sv == "case") return "Case-Sensitive Forms";
    if (sv == "ccmp") return "Glyph Composition / Decomposition";
    if (sv == "clig") return "Contextual Ligatures";
    if (sv == "cpsp") return "Capital Spacing";
    if (sv == "cswh") return "Contextual Swash";
    if (sv == "curs") return "Cursive Positioning";
    if (sv == "dlig") return "Discretionary Ligatures";
    if (sv == "dnom") return "Denominators";
    if (sv == "expt") return "Expert Forms";
    if (sv == "falt") return "Final Glyph on Line Alternates";
    if (sv == "fin2") return "Terminal Forms #2";
    if (sv == "fin3") return "Terminal Forms #3";
    if (sv == "fina") return "Terminal Forms";
    if (sv == "frac") return "Fractions";
    if (sv == "fwid") return "Full Widths";
    if (sv == "half") return "Half Forms";
    if (sv == "haln") return "Halant Forms";
    if (sv == "halt") return "Alternate Half Widths";
    if (sv == "hist") return "Historical Forms";
    if (sv == "hlig") return "Historical Ligatures";
    if (sv == "hngl") return "Hangul";
    if (sv == "hojo") return "Hojo Kanji Forms";
    if (sv == "hwid") return "Half Widths";
    if (sv == "init") return "Initial Forms";
    if (sv == "isol") return "Isolated Forms";
    if (sv == "ital") return "Italics";
    if (sv == "jalt") return "Justification Alternates";
    if (sv == "jp04") return "JIS2004 Forms";
    if (sv == "jp78") return "JIS78 Forms";
    if (sv == "jp83") return "JIS83 Forms";
    if (sv == "jp90") return "JIS90 Forms";
    if (sv == "kern") return "Kerning";
    if (sv == "liga") return "Standard Ligatures";
    if (sv == "lnum") return "Lining Figures";
    if (sv == "locl") return "Localized Forms";
    if (sv == "mark") return "Mark Positioning";
    if (sv == "med2") return "Medial Forms #2";
    if (sv == "medi") return "Medial Forms";
    if (sv == "mgrk") return "Mathematical Greek";
    if (sv == "mkmk") return "Mark to Mark Positioning";
    if (sv == "nalt") return "Alternate Annotation Forms";
    if (sv == "nlck") return "NLC Kanji Forms";
    if (sv == "nukt") return "Nukta Forms";
    if (sv == "numr") return "Numerators";
    if (sv == "onum") return "Oldstyle Figures";
    if (sv == "ordn") return "Ordinals";
    if (sv == "ornm") return "Ornaments";
    if (sv == "palt") return "Proportional Alternate Widths";
    if (sv == "pcap") return "Petite Capitals";
    if (sv == "pnum") return "Proportional Figures";
    if (sv == "pref") return "Pre-base Forms";
    if (sv == "pres") return "Pre-base Substitutions";
    if (sv == "pstf") return "Post-base Forms";
    if (sv == "psts") return "Post-base Substitutions";
    if (sv == "pwid") return "Proportional Widths";
    if (sv == "qwid") return "Quarter Widths";
    if (sv == "rand") return "Randomize";
    if (sv == "rclt") return "Required Contextual Alternates";
    if (sv == "rkrf") return "Rakar Forms";
    if (sv == "rlig") return "Required Ligatures";
    if (sv == "rphf") return "Reph Forms";
    if (sv == "rtla") return "Right-to-left Alternates";
    if (sv == "rtlm") return "Right-to-left Mirrored Forms";
    if (sv == "ruby") return "Ruby Notation Forms";
    if (sv == "rvrn") return "Required Variation Alternates";
    if (sv == "salt") return "Stylistic Alternates";
    if (sv == "sinf") return "Scientific Inferiors";
    if (sv == "size") return "Optical Size";
    if (sv == "smcp") return "Small Capitals";
    if (sv == "smpl") return "Simplified Forms";
    if (sv == "subs") return "Subscript";
    if (sv == "sups") return "Superscript";
    if (sv == "swsh") return "Swash";
    if (sv == "titl") return "Titling";
    if (sv == "tnum") return "Tabular Figures";
    if (sv == "trad") return "Traditional Forms";
    if (sv == "twid") return "Third Widths";
    if (sv == "unic") return "Unicase";
    if (sv == "valt") return "Alternate Vertical Metrics";
    if (sv == "vatu") return "Vattu Variants";
    if (sv == "vert") return "Vertical Writing";
    if (sv == "vhal") return "Alternate Vertical Half Metrics";
    if (sv == "vkna") return "Vertical Kana Alternates";
    if (sv == "vkrn") return "Vertical Kerning";
    if (sv == "vpal") return "Proportional Alternate Vertical Metrics";
    if (sv == "vrt2") return "Vertical Alternates and Rotation";
    if (sv == "vrtr") return "Vertical Alternates for Rotation";
    if (sv == "zero") return "Slashed Zero";

    if (sv.size() == 4 && sv[0] == 's' && sv[1] == 's' && std::isdigit(static_cast<unsigned char>(sv[2])) &&
        std::isdigit(static_cast<unsigned char>(sv[3]))) {
        const int num = (sv[2] - '0') * 10 + (sv[3] - '0');
        if (num >= 1 && num <= 20)
            return "Stylistic Set " + std::to_string(num);
    }
    if (sv.size() == 4 && sv[0] == 'c' && sv[1] == 'v' && std::isdigit(static_cast<unsigned char>(sv[2])) &&
        std::isdigit(static_cast<unsigned char>(sv[3]))) {
        const int num = (sv[2] - '0') * 10 + (sv[3] - '0');
        if (num >= 1 && num <= 99)
            return "Character Variant " + std::to_string(num);
    }
    return std::string(sv);
}

void collectTableFeatures(hb_face_t* hbFace, hb_tag_t tableTag, std::set<std::string>& outNames)
{
    if (!hbFace)
        return;
    const unsigned int count = hb_ot_layout_table_get_feature_tags(hbFace, tableTag, 0, nullptr, nullptr);
    if (count == 0)
        return;
    std::vector<hb_tag_t> tags(count);
    unsigned int fetched = count;
    hb_ot_layout_table_get_feature_tags(hbFace, tableTag, 0, &fetched, tags.data());
    for (unsigned int i = 0; i < fetched; ++i)
        outNames.insert(openTypeFeatureName(tags[i]));
}

bool containsAny(const std::string& haystack, std::initializer_list<const char*> needles)
{
    for (const char* n : needles) {
        if (haystack.find(n) != std::string::npos)
            return true;
    }
    return false;
}

} // namespace

FaceMetadata readFaceMetadata(const std::string& file, int faceIndex)
{
    FaceMetadata meta;
    FT_Library library = freeType();
    if (!library || file.empty())
        return meta;

    FT_Face ftFace = nullptr;
    if (FT_New_Face(library, file.c_str(), FT_Long(faceIndex & 0xFFFF), &ftFace) != 0 || !ftFace)
        return meta;

    meta.version = readSfntName(ftFace, TT_NAME_ID_VERSION_STRING);
    if (meta.version.rfind("Version ", 0) == 0 || meta.version.rfind("version ", 0) == 0)
        meta.version.erase(0, 8);
    meta.copyright = readSfntName(ftFace, TT_NAME_ID_COPYRIGHT);
    meta.manufacturer = readSfntName(ftFace, TT_NAME_ID_MANUFACTURER);
    meta.designer = readSfntName(ftFace, TT_NAME_ID_DESIGNER);
    meta.license = readSfntName(ftFace, TT_NAME_ID_LICENSE);
    meta.licenseUrl = readSfntName(ftFace, TT_NAME_ID_LICENSE_URL);
    meta.colorGlyphs = FT_HAS_COLOR(ftFace);

    hb_face_t* hbFace = hb_ft_face_create_referenced(ftFace);
    if (hbFace) {
        std::set<std::string> features;
        collectTableFeatures(hbFace, HB_OT_TAG_GSUB, features);
        collectTableFeatures(hbFace, HB_OT_TAG_GPOS, features);
        for (const std::string& name : features) {
            if (!meta.layoutFeatures.empty())
                meta.layoutFeatures += ", ";
            meta.layoutFeatures += name;
        }
        hb_face_destroy(hbFace);
    }

    FT_Done_Face(ftFace);
    return meta;
}

struct LicenseClassification
{
    LicenseGroup group = LicenseGroup::Unknown;
    std::string label;
};

LicenseClassification analyzeLicense(const FaceMetadata& metadata)
{
    const std::string lic = lowercased(metadata.license);
    const std::string url = lowercased(metadata.licenseUrl);
    const std::string copy = lowercased(metadata.copyright);
    const std::string mfg = lowercased(metadata.manufacturer);
    const std::string combined = lic + " " + url + " " + copy;

    if (combined.find_first_not_of(" \t\r\n") == std::string::npos)
        return {};

    // Check proprietary / restricted commercial terms first so fonts like Arial
    // (which mention MIT only for a sub-component) are classified accurately.
    const bool restrictedCommercial = containsAny(lic, {
        "other use is prohibited",
        "all rights reserved",
        "microsoft supplied font",
        "end user license",
        "eula",
    });

    if (!restrictedCommercial) {
        if (containsAny(combined, {"sil open font license", "open font license", "scripts.sil.org/ofl",
                                   "ofl-1.1", "ofl 1.1", "ofl-1.0", "ofl 1.0",
                                   "this font software is licensed under the sil"}))
            return {LicenseGroup::OpenFont, "SIL OFL"};
        if (containsAny(combined, {"apache license", "apache-2.0", "apache 2.0"}))
            return {LicenseGroup::OpenFont, "Apache 2.0"};
        if (containsAny(combined, {"ubuntu font licence", "ubuntu font license"}))
            return {LicenseGroup::OpenFont, "Ubuntu License"};
        if (containsAny(combined, {"gnu general public license", "gnu lesser general public",
                                   "gplv2", "gplv3", "gpl-", "with font exception"}))
            return {LicenseGroup::OpenFont, "GNU GPL"};
        if (containsAny(combined, {"mit license", "opensource.org/licenses/mit"}))
            return {LicenseGroup::OpenFont, "MIT License"};
        if (containsAny(combined, {"bitstream vera", "dejavu fonts", "gust font license", "latex project"}))
            return {LicenseGroup::OpenFont, "Open Font"};
        if (containsAny(combined, {"cc0", "public domain", "unlicense"}))
            return {LicenseGroup::OpenFont, "Public Domain"};
        if (containsAny(combined, {"creative commons", "creativecommons.org"}))
            return {LicenseGroup::OpenFont, "CC License"};
    }

    // Check "personal and commercial" / "free for commercial" before personal-only.
    if (containsAny(combined, {"personal and commercial", "personal & commercial", "free for commercial"}))
        return {LicenseGroup::Commercial, "Free Commercial"};

    // Personal use only / non-commercial / demo / trial
    if (containsAny(combined, {
            "personal use only",
            "for personal use",
            "personal use",
            "non-commercial",
            "noncommercial",
            "non commercial",
            "free for personal",
            "not for commercial",
            "no commercial",
            "demo only",
            "demo version",
            "trial only",
            "trial version",
            "personal only",
            "private use only",
            "free for home",
            "donationware",
        })) {
        return {LicenseGroup::Personal, "Personal Use"};
    }

    // Commercial / proprietary
    const std::string withMfg = combined + " " + mfg;
    if (restrictedCommercial || containsAny(withMfg, {
            "commercial",
            "monotype",
            "linotype",
            "adobe",
            "microsoft",
            "apple inc",
            "proprietary",
            "all rights reserved",
            "license agreement",
            "eula",
            "paratype",
            "urw",
        })) {
        return {LicenseGroup::Commercial, "Commercial"};
    }

    if (containsAny(combined, {"freeware", "free for all", "free font"}))
        return {LicenseGroup::OpenFont, "Free Use"};

    if (!lic.empty() || !url.empty())
        return {LicenseGroup::Unknown, "Custom License"};

    return {};
}

std::string classifyLicense(const FaceMetadata& metadata)
{
    return analyzeLicense(metadata).label;
}

LicenseGroup classifyLicenseGroup(const FaceMetadata& metadata)
{
    return analyzeLicense(metadata).group;
}

const char* licenseGroupName(LicenseGroup group)
{
    switch (group) {
    case LicenseGroup::Personal: return "Personal Use";
    case LicenseGroup::Commercial: return "Commercial";
    case LicenseGroup::OpenFont: return "Open Font / OFL";
    case LicenseGroup::Unknown: break;
    }
    return "Unknown";
}

} // namespace fm
