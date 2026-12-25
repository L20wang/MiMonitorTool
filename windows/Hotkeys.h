#pragma once

#include "PresetEngine.h"

#include <windows.h>

#include <map>
#include <string>
#include <vector>

class HotkeyManager
{
public:
    explicit HotkeyManager(HWND targetWindow = nullptr) : m_hwnd(targetWindow) {}
    ~HotkeyManager() { UnregisterAll(); }

    void SetWindow(HWND targetWindow) { m_hwnd = targetWindow; }

    // Registers all preset hotkeys plus built-in cycle preset hotkey (Ctrl+Alt+P)
    void SyncFromPresets(std::vector<GPro::PresetGroup> const& presets);
    void UnregisterAll();

    // Returns preset id for a WM_HOTKEY id, or "__cycle__" for cycle hotkey, or empty if unknown
    std::string ResolveAction(int hotkeyId) const;

private:
    HWND m_hwnd{ nullptr };
    std::map<int, std::string> m_idToAction;
};
