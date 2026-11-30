// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "base/command_line.h"
#include "ui/application.h"
#include "ui/font_manager_window.h"
#include "ui/icon.h"

using namespace cutefish;

// These glyphs are compiled into the binary. The xmlns URI is an XML namespace
// identifier, not a network resource, so no icon is fetched at runtime.
static constexpr const char* kFilterSvg =
    R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M2 3.5h12l-4.5 5.2v3.6l-3 1.2V8.7L2 3.5z"/></svg>)";

static constexpr const char* kRefreshSvg =
    R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M13.5 8a5.5 5.5 0 1 1-1.35-3.6"/><path d="M13.5 2.5v2.6h-2.6"/></svg>)";

static constexpr const char* kCloseSvg =
    R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"><path d="M4 4l8 8"/><path d="M12 4l-8 8"/></svg>)";

static constexpr const char* kLicenseSvg =
    R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.35" stroke-linecap="round" stroke-linejoin="round"><path d="M8 2v12"/><path d="M5 14h6"/><path d="M3 5l5-1.5L13 5"/><path d="M3 5l-1.5 4.5a1.8 1.8 0 0 0 3 0L3 5z"/><path d="M13 5l-1.5 4.5a1.8 1.8 0 0 0 3 0L13 5z"/></svg>)";

static constexpr const char* kPencilSvg =
    R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><path d="M11.5 2.5l2 2L5 13H3v-2z"/><path d="M10 4l2 2"/></svg>)";

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("Cutefish Font Manager");
    parser.setApplicationVersion(FONT_MANAGER_VERSION);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("files", "Font files or folders to install");
    parser.process(argc, argv);

    ui::Application app(argc, argv);
    app.setApplicationId("cutefish-font-manager");
    ui::Icon::registerGlyph("filter", kFilterSvg);
    ui::Icon::registerGlyph("refresh", kRefreshSvg);
    ui::Icon::registerGlyph("close", kCloseSvg);
    ui::Icon::registerGlyph("license", kLicenseSvg);
    ui::Icon::registerGlyph("pencil", kPencilSvg);

    fm::FontManagerWindow window(parser.positionalArguments());
    window.show();
    return app.run();
}
