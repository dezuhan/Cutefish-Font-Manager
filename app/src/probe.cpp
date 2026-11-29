#include "ui/application.h"
#include "ui/window.h"
#include "ui/window_header.h"
#include "ui/label.h"
#include "ui/list_view.h"
#include "ui/scroll_view.h"
#include "ui/search_field.h"
#include "ui/sidebar_divider.h"
#include "ui/dialog_window.h"
#include "ui/file_chooser.h"
#include "ui/toast.h"
#include "ui/progress_bar.h"
#include "ui/combo_box.h"
#include "ui/segmented_control.h"
#include "ui/slider.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/painter.h"
#include "ui/icon.h"
#include "ui/header_button.h"
#include "ui/round_image_button.h"
#include "ui/check_box.h"
#include "ui/drag.h"
#include "ui/file_drop_area.h"
#include "ui/color_provider.h"
#include "ui/font_file.h"
#include "ui/glyph_run.h"
#include "ui/button.h"
#include "ui/layout.h"
#include "ui/geometry.h"

int main() {
    auto families = cutefish::ui::fontFamilies();
    auto faces = cutefish::ui::readFontFaces("/nonexistent.ttf");
    (void)families; (void)faces;
    return 0;
}
