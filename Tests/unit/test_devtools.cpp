// Tests for the DevTools integration policy (Development/DevTools/ierb_devtools.*).

#include "ierb_test.h"
#include "ierb_devtools.h"

using ierb::devtools::MatchesShortcut;
using ierb::devtools::Panel;

TEST(DevTools, F12OpensDevTools) {
    EXPECT_TRUE(MatchesShortcut(ierb::devtools::kVkF12, false, false, false));
    EXPECT_TRUE(MatchesShortcut(ierb::devtools::kVkF12, true, false, false));
}

TEST(DevTools, ControlShiftIOpensDevTools) {
    EXPECT_TRUE(MatchesShortcut(ierb::devtools::kVkI, true, true, false));
    // Ctrl+I and Shift+I alone must not trigger DevTools.
    EXPECT_FALSE(MatchesShortcut(ierb::devtools::kVkI, true, false, false));
    EXPECT_FALSE(MatchesShortcut(ierb::devtools::kVkI, false, true, false));
}

TEST(DevTools, OtherKeysDoNotOpenDevTools) {
    EXPECT_FALSE(MatchesShortcut(0x41, false, false, false));
    EXPECT_FALSE(MatchesShortcut(0x43, true, true, false));
}

TEST(DevTools, AltIsNeverPartOfTheShortcut) {
    EXPECT_FALSE(MatchesShortcut(ierb::devtools::kVkF12, false, false, true));
    EXPECT_FALSE(MatchesShortcut(ierb::devtools::kVkI, true, true, true));
}

TEST(DevTools, RequiredPanelsAreAvailable) {
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Elements));
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Console));
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Sources));
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Network));
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Performance));
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Memory));
    EXPECT_TRUE(ierb::devtools::IsPanelAvailable(Panel::Application));
}

TEST(DevTools, LighthouseIsReportedAsUnavailable) {
    // The Chromium Embedded Framework does not bundle the Lighthouse frontend.
    // Advertising it would be a fake feature.
    EXPECT_FALSE(ierb::devtools::IsPanelAvailable(Panel::Lighthouse));

    size_t available = 0;
    for (Panel panel : ierb::devtools::AvailablePanels()) {
        if (panel == Panel::Lighthouse) ++available;
    }
    EXPECT_EQ(available, static_cast<size_t>(0));
}

TEST(DevTools, AvailablePanelsExcludeUnavailableOnes) {
    const auto all = ierb::devtools::AllPanels();
    const auto available = ierb::devtools::AvailablePanels();
    EXPECT_TRUE(all.size() > available.size());
    EXPECT_EQ(available.size(), static_cast<size_t>(7));
}

TEST(DevTools, PanelsHaveNamesAndDescriptions) {
    for (Panel panel : ierb::devtools::AllPanels()) {
        EXPECT_TRUE(ierb::devtools::PanelName(panel)[0] != L'\0');
        EXPECT_TRUE(ierb::devtools::PanelDescription(panel)[0] != L'\0');
    }
}

TEST(DevTools, FrontendUrlIsProvidedByTheEngine) {
    EXPECT_TRUE(ierb::devtools::kDevToolsFrontendUrl != nullptr);
    EXPECT_TRUE(ierb::devtools::IsDevToolsFrontendBundled());
    const std::wstring url = ierb::devtools::kDevToolsFrontendUrl;
    EXPECT_TRUE(url.compare(0, 9, L"devtools:") == 0);
}
