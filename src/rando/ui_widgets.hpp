#pragma once
// The SDK's letters, drawing and menu parts by the names they have here, and a header with the randomizer's version.
#include "ui/widgets.hpp"
#include "version.hpp"

namespace Rando::Ui {

using namespace ui;

class Widgets : public ui::Widgets {
protected:
    void Header(Canvas& c, const char* title, const char* ancient, const char* const* tabs, unsigned count, unsigned cur) {
        Str<32> version;
        version.Add("Version ").Add(VersionText(kRandomizerVersion).s);
        ui::Widgets::Header(c, title, ancient, version.s, tabs, count, cur);
    }
};

}  // namespace Rando::Ui
