// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "ui/font_file.h"

namespace cutefish::ui {
class FontSample;
}

namespace fm {

namespace base = cutefish::base;
namespace ui = cutefish::ui;

// High-level license grouping for sidebar filtering.
enum class LicenseGroup {
    Unknown,
    Personal,
    Commercial,
    OpenFont,
};

const char* licenseGroupName(LicenseGroup group);

// The OS/2 sFamilyClass family, which is what font managers group by.
enum class Category {
    Other,
    SansSerif,
    Serif,
    Display,
    Script,
    Symbol,
    HandWritten,
};

const char* categoryName(Category category);

// One face of one file: what a preview draws.
struct FaceRef
{
    std::string file;
    // The face in the file, as FontSample takes it.
    int index = 0;
    std::string style;
    std::string postScriptName;
    int weight = 400;
    bool italic = false;
    int revision = 0;
};

// A font file and where it is installed.
struct FileRef
{
    std::string path;
    std::vector<FaceRef> faces;
    // Under ~/.local/share/fonts (or ~/.fonts).
    bool user = false;
    // Under /usr/share/fonts or /usr/local/share/fonts.
    bool system = false;

    // Removable from the application: a user file, or a system one when this
    // process may write it.
    bool removable = false;
};

struct Family
{
    std::string name;
    Category category = Category::Other;
    LicenseGroup licenseGroup = LicenseGroup::Unknown;
    bool monospace = false;
    // The default face's file carries variation axes ('fvar' table).
    bool variable = false;
    // Every face of every file, upright first and by weight.
    std::vector<FaceRef> faces;
    std::vector<FileRef> files;
    // The upright face nearest 400, an index into faces.
    int defaultFace = 0;

    // The path of the file the face belongs to.
    const FaceRef& face(int index) const { return faces[size_t(index)]; }
    bool anyUser() const;
    bool anySystem() const;
    bool anyTtf() const;
    bool anyOtf() const;
    bool anyTtc() const;
    // One of the files that holds the face.
    std::string fileOf(const FaceRef& face) const;
};

// Every installed family, read through fontconfig, with the face details
// cached per file as they are asked for.
class Database
{
public:
    // Reads the font directories anew, as after an install.
    void scan();

    const std::vector<Family>& families() const { return m_families; }
    bool isEmpty() const { return m_families.empty(); }
    // The family whose name matches, ignoring case.
    const Family* find(const std::string& name) const;
    // The faces of a file with their coverage, read once.
    const std::vector<ui::FontFace>& facesOf(const std::string& file);

    // Manual license group overrides, keyed by family name and saved in the
    // user config so a wrong guess from the font metadata can be corrected.
    std::optional<LicenseGroup> licenseOverride(const std::string& family) const;
    void setLicenseOverride(const std::string& family, LicenseGroup group);
    void clearLicenseOverride(const std::string& family);

    // Manual category overrides, saved the same way.
    std::optional<Category> categoryOverride(const std::string& family) const;
    void setCategoryOverride(const std::string& family, Category category);
    void clearCategoryOverride(const std::string& family);

    // Manual fixed-width overrides, saved the same way.
    std::optional<bool> monoOverride(const std::string& family) const;
    void setMonoOverride(const std::string& family, bool monospace);
    void clearMonoOverride(const std::string& family);

private:
    void classify(Family& family);

    std::vector<Family> m_families;
    std::map<std::string, std::vector<ui::FontFace>> m_facesByFile;
    std::map<std::string, LicenseGroup> m_licenseOverrides;
    std::map<std::string, Category> m_categoryOverrides;
    std::map<std::string, bool> m_monoOverrides;
};

// The config file shared by the font database and the repository client.
std::string configFilePath();

// Where a font file lives.
struct FontLocation
{
    bool user = false;
    bool system = false;
    bool removable = false;
};

FontLocation locateFontFile(const std::string& path);
std::string userFontDirectory();
std::string systemFontDirectory();
// A family name made safe for one directory: no slashes, no leading dot.
std::string directoryNameForFamily(const std::string& family);

// Detailed SFNT + OpenType metadata read on demand for the selected face.
struct FaceMetadata
{
    std::string version;
    std::string copyright;
    std::string manufacturer;
    std::string designer;
    std::string license;
    std::string licenseUrl;
    bool colorGlyphs = false;
    std::string layoutFeatures;
};

// Reads SFNT name strings, color glyph flag, and OpenType layout features.
FaceMetadata readFaceMetadata(const std::string& file, int faceIndex);

// Classifies license metadata into a short 1-2 word badge label
// (e.g. "SIL OFL", "Personal Use", "Commercial", "MIT License").
std::string classifyLicense(const FaceMetadata& metadata);

// Classifies license metadata into Personal / Commercial / OpenFont / Unknown
// for sidebar filtering.
LicenseGroup classifyLicenseGroup(const FaceMetadata& metadata);

} // namespace fm
