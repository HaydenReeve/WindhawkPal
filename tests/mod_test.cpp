// Unit tests for the mod's input logic. The mod source compiles here against
// the fakes in shim/, and each test feeds events straight to its hooks.

#ifndef MOD_SOURCE
#define MOD_SOURCE "../src/replace-start-with-command-palette.wh.cpp"
#endif
#include MOD_SOURCE

#include <cstdio>

int g_failures;

#define CHECK(condition)                                                \
    do {                                                                \
        if (!(condition)) {                                             \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__,       \
                        #condition);                                    \
            g_failures++;                                               \
        }                                                               \
    } while (0)

constexpr DWORD kPalettePid = 1234;
const HWND kPaletteWindow = (HWND)0x1;

void Reset() {
    StopBuffering();
    ZeroMemory(g_keyDown, sizeof(g_keyDown));
    g_winDown = false;
    g_chord = false;
    g_pressHadInput = false;
    g_winUpTime = 0;
    g_lastChord = false;
    CancelPendingAction();
    g_palettePid = 0;
    fake::Reset();
    fake::settings.clear();
    LoadSettings();
}

LRESULT Key(DWORD vk, bool up, DWORD scanCode = 0) {
    KBDLLHOOKSTRUCT key{};
    key.vkCode = vk;
    key.scanCode = scanCode ? scanCode : MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    key.flags = up ? LLKHF_UP : 0;
    return KeyboardProc(HC_ACTION, up ? WM_KEYUP : WM_KEYDOWN, (LPARAM)&key);
}

void Press(DWORD vk) {
    Key(vk, false);
    Key(vk, true);
}

// A key event at a hook timestamp in milliseconds, for the bounce guard.
LRESULT KeyAt(DWORD time, DWORD vk, bool up) {
    KBDLLHOOKSTRUCT key{};
    key.vkCode = vk;
    key.scanCode = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    key.flags = up ? LLKHF_UP : 0;
    key.time = time;
    return KeyboardProc(HC_ACTION, up ? WM_KEYUP : WM_KEYDOWN, (LPARAM)&key);
}

void GuardOn() {
    fake::settings[L"bounceGuard"] = L"on";
    LoadSettings();
}

int PostedCount(UINT message) {
    int count = 0;
    for (const auto& posted : fake::posted) {
        count += posted.message == message;
    }
    return count;
}

int SentDowns(WORD vk) {
    int count = 0;
    for (const INPUT& input : fake::sent) {
        count += input.ki.wVk == vk && !(input.ki.dwFlags & KEYEVENTF_KEYUP);
    }
    return count;
}

bool Tapped() { return PostedCount(kMsgTap) > 0; }
int MasksSent() { return SentDowns(kMaskKey); }

// Types a B and checks that the focused window gets it at once, with no second
// copy replayed later.
bool TypingGoesStraightThrough() {
    bool passed = Key('B', false) == 0 && Key('B', true) == 0;
    Flush();
    return passed && SentDowns('B') == 0;
}

void PlainTapSummonsAndMasksStart() {
    Reset();
    Press(VK_LWIN);
    CHECK(Tapped());
    CHECK(MasksSent() == 1);
}

void HeldKeyRepeatsKeepTheTap() {
    Reset();
    Key(VK_F13, false);
    Key(VK_LWIN, false);
    Key(VK_F13, false);
    Key(VK_F13, false);
    Key(VK_LWIN, true);
    CHECK(Tapped());
}

void NewKeyWithWinIsAChord() {
    Reset();
    Key(VK_LWIN, false);
    Press('E');
    Key(VK_LWIN, true);
    CHECK(!Tapped());
    CHECK(MasksSent() == 0);
}

void CtrlRolledIntoWinIsATap() {
    Reset();
    Key(VK_LCONTROL, false);
    Key(VK_LWIN, false);
    Key(VK_LCONTROL, true);
    Key(VK_LWIN, true);
    CHECK(Tapped());
    CHECK(MasksSent() == 1);
}

void CtrlHeldThroughWinIsAChordThatMasksStart() {
    Reset();
    Key(VK_LCONTROL, false);
    Key(VK_LWIN, false);
    Key(VK_LWIN, true);
    Key(VK_LCONTROL, true);
    CHECK(!Tapped());
    CHECK(MasksSent() == 1);
}

void WinClickIsAChordThatMasksStartOnce() {
    Reset();
    Key(VK_LWIN, false);
    OnMouseButton(false);
    OnMouseButton(false);
    Key(VK_LWIN, true);
    CHECK(!Tapped());
    CHECK(MasksSent() == 1);
}

// The bounce sequences below model a keyboard whose Win switch bounces. The
// Win+V release bounce and the blip before a press replay logged timings.

void GuardOffActsOnEachTapAtOnce() {
    Reset();
    KeyAt(1000, VK_LWIN, false);
    KeyAt(1032, VK_LWIN, true);
    KeyAt(1063, VK_LWIN, false);
    KeyAt(1079, VK_LWIN, true);
    CHECK(PostedCount(kMsgTap) == 2);
}

void GuardWaitsOutTheWindowBeforeActing() {
    Reset();
    GuardOn();
    KeyAt(1000, VK_LWIN, false);
    KeyAt(1100, VK_LWIN, true);
    CHECK(MasksSent() == 1);
    CHECK(!Tapped());
    PostPendingAction();
    CHECK(PostedCount(kMsgTap) == 1);
}

void GuardMergesABounceAfterATap() {
    Reset();
    GuardOn();
    CHECK(KeyAt(1000, VK_LWIN, false) == 0);
    CHECK(KeyAt(1032, VK_LWIN, true) == 0);
    CHECK(KeyAt(1063, VK_LWIN, false) == 0);
    CHECK(KeyAt(1079, VK_LWIN, true) == 0);
    PostPendingAction();
    CHECK(PostedCount(kMsgTap) == 1);
    CHECK(MasksSent() == 2);
}

void GuardKeepsWinVWhenItsReleaseBounces() {
    Reset();
    GuardOn();
    CHECK(KeyAt(5265, VK_LWIN, false) == 0);
    CHECK(KeyAt(5296, 'V', false) == 0);
    CHECK(KeyAt(5360, 'V', true) == 0);
    CHECK(KeyAt(5375, VK_LWIN, true) == 0);
    CHECK(KeyAt(5390, VK_LWIN, false) == 0);
    CHECK(KeyAt(5421, VK_LWIN, true) == 0);
    PostPendingAction();
    CHECK(!Tapped());
    CHECK(TypingGoesStraightThrough());
    CHECK(MasksSent() == 1);
}

void GuardMergesABlipBeforeAPress() {
    Reset();
    GuardOn();
    KeyAt(2662, VK_LWIN, false);
    KeyAt(2685, VK_LWIN, true);
    KeyAt(2762, VK_LWIN, false);
    KeyAt(2820, VK_LWIN, true);
    KeyAt(2841, VK_LWIN, false);
    KeyAt(2864, VK_LWIN, true);
    PostPendingAction();
    CHECK(PostedCount(kMsgTap) == 1);
}

void GuardKeepsWinVStraightAfterATap() {
    Reset();
    GuardOn();
    KeyAt(1000, VK_LWIN, false);
    KeyAt(1080, VK_LWIN, true);
    CHECK(KeyAt(1140, VK_LWIN, false) == 0);
    CHECK(KeyAt(1170, 'V', false) == 0);
    CHECK(KeyAt(1220, 'V', true) == 0);
    CHECK(KeyAt(1300, VK_LWIN, true) == 0);
    PostPendingAction();
    CHECK(!Tapped());
    CHECK(TypingGoesStraightThrough());
}

void GuardActsOnTwoTapsPastTheWindow() {
    Reset();
    GuardOn();
    KeyAt(1000, VK_LWIN, false);
    KeyAt(1100, VK_LWIN, true);
    PostPendingAction();
    KeyAt(1300, VK_LWIN, false);
    KeyAt(1400, VK_LWIN, true);
    PostPendingAction();
    CHECK(PostedCount(kMsgTap) == 2);
}

void GuardBounceWhilePaletteInFrontClosesOnce() {
    Reset();
    GuardOn();
    g_palettePid = kPalettePid;
    fake::foreground = kPaletteWindow;
    fake::foregroundPid = kPalettePid;
    KeyAt(1000, VK_LWIN, false);
    KeyAt(1032, VK_LWIN, true);
    KeyAt(1063, VK_LWIN, false);
    KeyAt(1079, VK_LWIN, true);
    PostPendingAction();
    CHECK(PostedCount(kMsgClose) == 1);
    CHECK(!Tapped());
}

void StickyKeysTurnsTheModOff() {
    Reset();
    fake::stickyKeys = true;
    Press(VK_LWIN);
    CHECK(!Tapped());
    CHECK(MasksSent() == 0);
}

void TapWithPaletteInFrontCloses() {
    Reset();
    g_palettePid = kPalettePid;
    fake::foreground = kPaletteWindow;
    fake::foregroundPid = kPalettePid;
    Press(VK_LWIN);
    CHECK(PostedCount(kMsgClose) == 1);
    CHECK(!Tapped());
    CHECK(TypingGoesStraightThrough());
}

void TypedKeysWaitForThePalette() {
    Reset();
    Press(VK_LWIN);
    fake::sent.clear();
    CHECK(Key('A', false) == 1);
    CHECK(Key('A', true) == 1);
    CHECK(fake::sent.empty());
    Flush();
    CHECK(SentDowns('A') == 1);
    CHECK(TypingGoesStraightThrough());
}

void EnterWaitsForTheResults() {
    Reset();
    Press(VK_LWIN);
    fake::sent.clear();
    Press('A');
    Press(VK_RETURN);
    Press('B');
    Flush();
    CHECK(SentDowns('A') == 1);
    CHECK(SentDowns(VK_RETURN) == 0);
    // A click ends the wait.
    OnMouseButton(false);
    CHECK(SentDowns(VK_RETURN) == 1);
    CHECK(SentDowns('B') == 1);
}

void UnicodeTextReplaysItsCharacter() {
    Reset();
    Press(VK_LWIN);
    fake::sent.clear();
    Key(VK_PACKET, false, 0xE9);
    Key(VK_PACKET, true, 0xE9);
    Flush();
    CHECK(fake::sent.size() == 2);
    CHECK(fake::sent[0].ki.wVk == 0);
    CHECK(fake::sent[0].ki.wScan == 0xE9);
    CHECK(fake::sent[0].ki.dwFlags & KEYEVENTF_UNICODE);
}

void DesktopSwitchReleasesReplayedKeys() {
    Reset();
    Press(VK_LWIN);
    Key('A', false);
    Press(VK_RETURN);
    Flush();
    Key('A', true);
    fake::sent.clear();
    WinEventProc(nullptr, EVENT_SYSTEM_DESKTOPSWITCH, nullptr, 0, 0, 0, 0);
    CHECK(fake::sent.size() == 1);
    CHECK(fake::sent[0].ki.wVk == 'A');
    CHECK(fake::sent[0].ki.dwFlags & KEYEVENTF_KEYUP);
    CHECK(TypingGoesStraightThrough());
}

int main() {
    struct {
        const char* name;
        void (*run)();
    } tests[] = {
#define TEST(name) {#name, name}
        TEST(PlainTapSummonsAndMasksStart),
        TEST(HeldKeyRepeatsKeepTheTap),
        TEST(NewKeyWithWinIsAChord),
        TEST(CtrlRolledIntoWinIsATap),
        TEST(CtrlHeldThroughWinIsAChordThatMasksStart),
        TEST(WinClickIsAChordThatMasksStartOnce),
        TEST(GuardOffActsOnEachTapAtOnce),
        TEST(GuardWaitsOutTheWindowBeforeActing),
        TEST(GuardMergesABounceAfterATap),
        TEST(GuardKeepsWinVWhenItsReleaseBounces),
        TEST(GuardMergesABlipBeforeAPress),
        TEST(GuardKeepsWinVStraightAfterATap),
        TEST(GuardActsOnTwoTapsPastTheWindow),
        TEST(GuardBounceWhilePaletteInFrontClosesOnce),
        TEST(StickyKeysTurnsTheModOff),
        TEST(TapWithPaletteInFrontCloses),
        TEST(TypedKeysWaitForThePalette),
        TEST(EnterWaitsForTheResults),
        TEST(UnicodeTextReplaysItsCharacter),
        TEST(DesktopSwitchReleasesReplayedKeys),
#undef TEST
    };
    for (const auto& test : tests) {
        int before = g_failures;
        test.run();
        std::printf("%s %s\n", g_failures == before ? "pass" : "FAIL",
                    test.name);
    }
    return g_failures ? 1 : 0;
}
