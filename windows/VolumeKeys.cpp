#include "VolumeKeys.h"
#include <future>

thread_local VolumeKeys* VolumeKeys::s_current = nullptr;

bool VolumeKeys::Start(std::function<void(VolumeKeyAction)> onAction)
{
    if (Running()) return true;
    m_onAction = std::move(onAction);
    std::promise<bool> ready;
    auto result = ready.get_future();
    try
    {
        m_thread = std::thread([this, ready = std::move(ready)]() mutable {
            m_threadId = GetCurrentThreadId();
            MSG message{};
            PeekMessageW(&message, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
            s_current = this;
            auto hook = SetWindowsHookExW(WH_KEYBOARD_LL, &VolumeKeys::Hook, GetModuleHandleW(nullptr), 0);
            ready.set_value(hook != nullptr);
            if (hook)
            {
                while (GetMessageW(&message, nullptr, 0, 0) > 0)
                {
                    TranslateMessage(&message);
                    DispatchMessageW(&message);
                }
                UnhookWindowsHookEx(hook);
            }
            s_current = nullptr;
        });
    }
    catch (...) { return false; }
    if (result.get()) return true;
    m_thread.join();
    m_threadId = 0;
    return false;
}

void VolumeKeys::Stop()
{
    m_capture = false;
    if (m_thread.joinable())
    {
        PostThreadMessageW(m_threadId, WM_QUIT, 0, 0);
        m_thread.join();
    }
    m_threadId = 0;
    m_policy = {};
    m_onAction = {};
}

LRESULT CALLBACK VolumeKeys::Hook(int code, WPARAM message, LPARAM data)
{
    auto self = s_current;
    if (code == HC_ACTION && self &&
        (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP))
    {
        auto const& event = *reinterpret_cast<KBDLLHOOKSTRUCT const*>(data);
        std::optional<VolumeKey> key;
        if (event.vkCode == VK_VOLUME_UP) key = VolumeKey::Up;
        else if (event.vkCode == VK_VOLUME_DOWN) key = VolumeKey::Down;
        else if (event.vkCode == VK_VOLUME_MUTE) key = VolumeKey::Mute;
        if (key)
        {
            bool altDown = (event.flags & LLKHF_ALTDOWN) != 0 || (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
            bool otherMod = false;
            for (int vk : { VK_CONTROL, VK_SHIFT, VK_LWIN, VK_RWIN })
                otherMod = otherMod || (GetAsyncKeyState(vk) & 0x8000) != 0;
            bool down = (message == WM_KEYDOWN || message == WM_SYSKEYDOWN);
            auto mode = self->m_mode.load();
            auto decision = self->m_policy.Decide(*key, down, altDown, otherMod, self->m_capture.load(), mode);
            if (decision.action && self->m_onAction)
            {
                try { self->m_onAction(*decision.action); }
                catch (...) {} // 异常不能越过系统钩子边界。
            }
            if (decision.consume)
            {
                // Suppress menu-bar activation when Alt is released after Alt+Volume
                if (down && mode == VolumeKeyMode::AltForMonitor && altDown)
                {
                    INPUT dummy{};
                    dummy.type = INPUT_KEYBOARD;
                    dummy.ki.wVk = 0xFF;
                    dummy.ki.dwFlags = KEYEVENTF_KEYUP;
                    SendInput(1, &dummy, sizeof(dummy));
                }
                return 1;
            }
        }
    }
    return CallNextHookEx(nullptr, code, message, data);
}
