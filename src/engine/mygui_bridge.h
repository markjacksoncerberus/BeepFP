#pragma once
#include <vector>

namespace bfp {

class MyGuiBridge {
public:
    bool Init();
    bool IsReady() const { return initialized_; }

    // Hide / show Kenshi's software/MyGUI mouse cursor (with verbose state-change logging)
    void SetCursorVisible(bool visible);
    bool IsCursorVisible() const;

    // Hide cluttered RTS bottom/side panels while keeping Stats, Health, and Squad bar
    void ApplyMinimalFpHud(bool enableMinimal, bool hideAllHud);
    size_t GetHiddenPanelCount() const { return hiddenWidgets_.size(); }

    // Check if any visible MyGUI widget (root or child up to depth 2) matches substring
    bool IsWidgetSubstringVisible(const char* needle) const;

    // Drop cached MyGUI::Widget* pointers safely WITHOUT dereferencing during world unload / New Game!
    void ResetOnWorldUnload();

private:
    struct SavedWidgetState {
        void* widget = nullptr;
        bool  wasVisible = true;
    };

    bool initialized_ = false;
    bool minimalActive_ = false;
    bool minimalHideAll_ = false;
    int  lastCursorReq_ = -1;
    std::vector<SavedWidgetState> hiddenWidgets_;
};

MyGuiBridge& GetMyGui();

} // namespace bfp
