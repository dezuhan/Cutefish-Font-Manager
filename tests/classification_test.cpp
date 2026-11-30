// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

// Checks the pure classification helpers that do not need an installed font.

#include <cstdio>
#include <cstdlib>
#include <string>

#include "font_database.h"

namespace {

int failures = 0;

void check(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::fprintf(stderr, "FAIL: %s\n", what.c_str());
    ++failures;
}

void checkLicense(const char* license, fm::LicenseGroup expected, const std::string& what)
{
    fm::FaceMetadata metadata;
    metadata.license = license;
    check(fm::classifyLicenseGroup(metadata) == expected, what);
}

void checkEmptyLicense()
{
    fm::FaceMetadata metadata;
    check(fm::classifyLicenseGroup(metadata) == fm::LicenseGroup::Unknown,
          "empty metadata stays unknown");
    check(fm::classifyLicense(metadata).empty(), "empty metadata has no label");
}

void checkOpenFontLicenses()
{
    checkLicense("This Font Software is licensed under the SIL Open Font License, Version 1.1.",
                 fm::LicenseGroup::OpenFont, "SIL OFL is Open Font");
    checkLicense("Licensed under the Apache License, Version 2.0", fm::LicenseGroup::OpenFont,
                 "Apache is Open Font");
    checkLicense("The MIT License (MIT)", fm::LicenseGroup::OpenFont, "MIT is Open Font");
    checkLicense("Public Domain", fm::LicenseGroup::OpenFont, "public domain is Open Font");
}

void checkPersonalLicenses()
{
    checkLicense("Free for personal use only", fm::LicenseGroup::Personal,
                 "personal use is Personal");
    checkLicense("This font is donationware", fm::LicenseGroup::Personal,
                 "donationware is Personal");
    checkLicense("Non-commercial use only", fm::LicenseGroup::Personal,
                 "non-commercial is Personal");
}

void checkCommercialLicenses()
{
    checkLicense("Microsoft supplied font. All rights reserved.", fm::LicenseGroup::Commercial,
                 "restricted vendor font is Commercial");
    checkLicense("Monotype Imaging Inc.", fm::LicenseGroup::Commercial,
                 "Monotype is Commercial");
}

void checkFreeCommercial()
{
    checkLicense("Free for personal and commercial use", fm::LicenseGroup::Commercial,
                 "personal and commercial is Commercial");
}

void checkNames()
{
    check(std::string(fm::categoryName(fm::Category::SansSerif)) == "Sans Serif",
          "Sans Serif name");
    check(std::string(fm::categoryName(fm::Category::HandWritten)) == "Hand Written",
          "Hand Written name");
    check(std::string(fm::categoryName(fm::Category::Other)) == "Other", "Other name");
    check(std::string(fm::licenseGroupName(fm::LicenseGroup::OpenFont)) == "Open Font / OFL",
          "Open Font label");
    check(std::string(fm::licenseGroupName(fm::LicenseGroup::Unknown)) == "Unknown",
          "Unknown label");
}

} // namespace

int main()
{
    checkEmptyLicense();
    checkOpenFontLicenses();
    checkPersonalLicenses();
    checkCommercialLicenses();
    checkFreeCommercial();
    checkNames();

    if (failures == 0) {
        std::printf("All classification checks passed.\n");
        return EXIT_SUCCESS;
    }
    std::fprintf(stderr, "%d check(s) failed.\n", failures);
    return EXIT_FAILURE;
}
