#include <Windows.h>

#include "graphics.h"
#include "input.h"
#include "util.h"
#include "vector.h"

#include "hooking/hooking.h"

#include "game/clock.h"
#include "game/debug_renderer.h"
#include "game/input_manager.h"
#include "game/ui_manager.h"

static const int32_t _numHintsPerPage = 10;

void Input::FocusChanged(bool lost_focus)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_hasFocus = !lost_focus;

    m_spawnMenu.CancelClick();
    if (m_overlay != Overlay::None && !jc::IsGameplayActive()) {
        SetOverlay(Overlay::None);
    }

    // The game restores its own input focus after an Alt+Tab.
    if (m_overlay != Overlay::None && !lost_focus) {
        if (const auto input = jc::Input::CInputDeviceManager::Get()) {
            input->m_hasFocus = false;
        }
    }
}

void Input::SetOverlay(Overlay overlay)
{
    const bool wasOpen = m_overlay != Overlay::None;
    const bool nowOpen = overlay != Overlay::None;
    if (wasOpen != nowOpen) {
        const auto ui = jc::CUIManager::Get();
        if (nowOpen) {
            m_hiddenHud = ui;
            if (ui) {
                m_hudWasActive = ui->m_active;
                ui->m_active = false;
            }
        } else {
            if (ui && ui == m_hiddenHud) {
                ui->m_active = m_hudWasActive;
            }
            m_hiddenHud = nullptr;
        }
        if (const auto input = jc::Input::CInputDeviceManager::Get()) {
            input->m_hasFocus = !nowOpen && m_hasFocus;
        }
    }

    if (overlay == Overlay::Console || m_overlay == Overlay::Console) {
        m_currentHistory = 0;
        m_selectedHint = -1;
        m_hintPage = 0;
    }

    m_overlay = overlay;
    if (m_overlay == Overlay::SpawnMenu) {
        m_spawnMenu.Open();
    }
}

void Input::Draw(HWND window)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (m_overlay == Overlay::None) {
        return;
    }
    if (!jc::IsGameplayActive()) {
        SetOverlay(Overlay::None);
        return;
    }

    const auto debug = jc::CDebugRenderer::Get();
    const auto debug_renderer = debug ? debug->m_primitiveRenderer : nullptr;
    if (m_overlay == Overlay::SpawnMenu) {
        if (debug_renderer) {
            m_spawnMenu.Draw(window, *debug_renderer);
        }
        return;
    }

    static const float _hintItemHeight = 0.02f;
    static const float _fontSizeInput  = 0.0155f;
    static const float _fontSizeHint   = 0.0133f;

    if (debug_renderer) {
        // draw hints
        if (m_cmd && m_hints.size() > 0) {
            const auto  count        = std::clamp<uint32_t>((m_hints.size() - m_hintPage), 0, _numHintsPerPage);
            const float total_height = (_hintItemHeight * count);

            debug_renderer->DebugRectGradient({0, (0.94f - total_height - 0.02f)}, {0.5f, 0.94f}, 0xB4000000,
                                              0x00000000);

            for (uint32_t i = 0; i < count; ++i) {
                // draw current hint
                const float y = (0.9325f - total_height + (_hintItemHeight * i));
                Graphics::Get()->DrawString(m_hints[i + m_hintPage], 0.0195f, y, _fontSizeHint, 0xFFFFFFFF);

                if ((i + m_hintPage) == m_selectedHint) {
                    Graphics::Get()->DrawString("> ", 0.0078f, y, _fontSizeHint, 0xFFFFFFFF);
                }
            }
        }

        // draw current input text
        debug_renderer->DebugRectGradient({0, 0.95f}, {0.5f, 1}, 0xE1000000, 0x00000000);
        Graphics::Get()->DrawString(m_history[0], 0.0195f, 0.965f, _fontSizeInput, 0xFFFFFFFF);

        if (m_selectedHint == -1) {
            Graphics::Get()->DrawString("> ", 0.0078f, 0.965f, _fontSizeInput, 0xFFFFFFFF);
        }
    }
}

bool Input::WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    if (!jc::IsGameplayActive()) {
        if (m_overlay != Overlay::None) {
            SetOverlay(Overlay::None);
        }
        return false;
    }
    if (!m_hasFocus) {
        return false;
    }

    const bool tilde = ((lParam >> 16) & 0xFF) == 41;
    if ((message == WM_KEYDOWN || message == WM_KEYUP) && (tilde || wParam == VK_F1)) {
        if (message == WM_KEYDOWN && (lParam & (1L << 30)) == 0) {
            const auto target = wParam == VK_F1 ? Overlay::SpawnMenu : Overlay::Console;
            SetOverlay(m_overlay == target ? Overlay::None : target);
        }
        return true;
    }
    if (message == WM_CHAR && tilde) {
        return true;
    }

    if (m_overlay == Overlay::SpawnMenu) {
        if (message == WM_KEYUP && wParam == VK_ESCAPE) {
            SetOverlay(Overlay::None);
            return true;
        }
        return m_spawnMenu.WndProc(window, message, wParam, lParam);
    }
    return m_overlay == Overlay::Console && ConsoleWndProc(message, wParam, lParam);
}

bool Input::ConsoleWndProc(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
        // fix ESC key still getting passed to the game when closing the input window
        // closing the console gives focus back to the input manager and
        // if we leave it on KEYDOWN the game will then see the ESC key as down
        case WM_KEYUP: {
            if (wParam == VK_ESCAPE && m_selectedHint == -1 && m_history[0].size() == 0) {
                SetOverlay(Overlay::None);
                return true;
            }

            break;
        }

        case WM_KEYDOWN: {
            // handle history navigation
            switch (wParam) {
                // handle CTRL + V
                case 0x56: {
                    if (GetAsyncKeyState(VK_CONTROL) && (lParam >> 30) == 0) {
                        m_selectedHint = -1;
                        m_hintPage     = 0;
                        m_history[0].append(util::GetClipboard());
                        UpdateCurrentCommand();
                        return true;
                    }

                    break;
                }

                case VK_ESCAPE: {
                    if (m_selectedHint == -1) {
                        if (m_history[0].size() > 0) {
                            m_history[0]     = "";
                            m_cmdText        = "";
                            m_cmdArguments   = "";
                            m_currentHistory = 0;
                            m_hints.clear();
                        }
                    } else {
                        m_selectedHint = -1;
                        m_hintPage     = 0;
                    }

                    return true;
                }

                case VK_UP: {
                    // previous history item
                    if (m_selectedHint == -1) {
                        if (m_currentHistory == 0) {
                            m_currentHistory = (m_history.size() - 1);
                        } else if (m_currentHistory > 1) {
                            --m_currentHistory;
                        }

                        m_history[0] = m_history[m_currentHistory];
                        UpdateCurrentCommand(false);
                        m_hints.clear();
                    }
                    // previous hint item
                    else {
                        if ((m_selectedHint % _numHintsPerPage) == 0) {
                            m_hintPage = std::max((m_hintPage - _numHintsPerPage), 0);
                        }

                        m_selectedHint = std::max(--m_selectedHint, 0);
                    }

                    return true;
                }

                case VK_DOWN: {
                    // next history item
                    if (m_selectedHint == -1) {
                        if (m_currentHistory > 0 && m_currentHistory < (m_history.size() - 1)) {
                            ++m_currentHistory;
                            m_history[0] = m_history[m_currentHistory];
                        } else if (m_currentHistory == (m_history.size() - 1)) {
                            m_currentHistory = 0;
                            m_history[0]     = "";
                        }

                        UpdateCurrentCommand(false);
                        m_hints.clear();
                    }
                    // next hint item
                    else {
                        const auto size = m_hints.size();
                        if (m_selectedHint != (size - 1)) {
                            ++m_selectedHint;

                            if (size > _numHintsPerPage && (m_selectedHint % _numHintsPerPage) == 0) {
                                m_hintPage += _numHintsPerPage;
                            }
                        }
                    }

                    return true;
                }

                // move focus into the hints list
                case VK_TAB: {
                    if (m_selectedHint == -1 && m_hints.size() > 0) {
                        m_selectedHint = 0;
                        m_hintPage     = 0;
                    }

                    return true;
                }
            }
            break;
        }

        // handle input
        case WM_CHAR: {
            if (wParam > 0 && wParam < 0x10000) {
                // ignore input if the control key is down
                if (GetAsyncKeyState(VK_CONTROL)) {
                    break;
                }

                switch (wParam) {
                    case VK_RETURN: {
                        // use the current hint as the command argument
                        if (m_selectedHint != -1) {
                            m_cmdArguments = m_hints[m_selectedHint];
                            m_history[0]   = (m_cmdText + " " + m_cmdArguments);
                            m_selectedHint = -1;
                            m_hintPage     = 0;
                            m_hints.clear();
                            break;
                        }

                        const auto input_text = m_history[0];
                        m_history[0]          = "";
                        m_currentHistory      = 0;

                        if (m_cmd) {
                            if (m_cmd->Handler(m_cmdArguments)) {
                                AddToHistory(input_text);
                            }
                        } else if (m_fnCommands.size() > 0) {
                            const auto it = m_fnCommands.find(m_cmdText);
                            if (it != m_fnCommands.end()) {
                                (*it).second(m_cmdArguments);
                                AddToHistory(input_text);
                            }
                        }

                        m_cmd = nullptr;
                        m_cmdText.clear();
                        m_cmdArguments.clear();
                        SetOverlay(Overlay::None);
                        return true;
                    }

                    case VK_BACK: {
                        m_selectedHint = -1;
                        m_hintPage     = 0;

                        if (m_history[0].size() > 0) {
                            m_history[0].pop_back();
                            UpdateCurrentCommand();
                        }

                        break;
                    }

                    case VK_ESCAPE:
                    case VK_TAB: {
                        break;
                    }

                    default: {
                        m_selectedHint = -1;
                        m_hintPage     = 0;
                        m_history[0].push_back((unsigned short)wParam);
                        UpdateCurrentCommand();
                        break;
                    }
                }
            }

            break;
        }
    }

    // if we are drawing the input, don't let the game have any inputs
    return m_overlay == Overlay::Console;
}

bool Input::UpdateCurrentCommand(bool update_hints)
{
    const auto input_text = m_history[0];
    if (input_text.size() > 0) {
        const auto idx = input_text.find_first_of(' ');
        if (idx != std::string::npos) {
            m_cmdText      = input_text.substr(0, idx);
            m_cmdArguments = input_text.substr(idx + 1, input_text.length());
        } else {
            m_cmdText      = input_text;
            m_cmdArguments = "";
        }

        auto it = m_commands.find(m_cmdText);
        if (it != m_commands.end()) {
            m_cmd = (*it).second.get();
            if (update_hints) {
                m_hints = m_cmd->GetHints(m_cmdArguments);
            }

            return true;
        }
    }

    m_cmd = nullptr;
    return false;
}

void Input::AddToHistory(const std::string &command)
{
    if (m_history.back() != command) {
        // clear after 100 entries
        if (m_history.size() > 100) {
            m_history.clear();
            m_history.push_back("");
        }

        m_history.push_back(command);
    }
}
