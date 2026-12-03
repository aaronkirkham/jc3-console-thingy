#include "spawn_menu.h"

#include <windowsx.h>

#include <algorithm>
#include <iterator>
#include <string_view>

#include "commands/spawn.h"
#include "game/debug_renderer.h"
#include "graphics.h"

namespace
{
struct Rect {
    float left, top, right, bottom;

    bool Contains(CVector2f point) const
    {
        return point.x >= left && point.x < right && point.y >= top && point.y < bottom;
    }

    void Fill(jc::PrimitiveRendererImpl& renderer, uint32_t color) const
    {
        renderer.DebugRectGradient({left, top}, {right, bottom}, color, color);
    }
};

constexpr const wchar_t* categories[] = {L"Машины", L"Авиация", L"Лодки", L"NPC"};
constexpr int categoryCount = static_cast<int>(std::size(categories));
constexpr size_t maxQueryLength = 72;

constexpr Rect panel{0.18f, 0.145f, 0.82f, 0.855f};
constexpr Rect search{0.205f, 0.305f, 0.795f, 0.366f};
constexpr Rect spawnButton{0.652f, 0.759f, 0.795f, 0.812f};

// FW1 takes AABBGGRR text colors. The game's primitives take AARRGGBB.
constexpr uint32_t textColor = 0xFFEDF4F6;
constexpr uint32_t mutedText = 0xFFB4BFCA;
constexpr uint32_t accentText = 0xFFFFDB95;

Rect CategoryRect(int index)
{
    const float left = 0.205f + index * 0.15f;
    return {left, 0.236f, left + 0.14f, 0.286f};
}

Rect RowRect(int index)
{
    const float top = 0.391f + index * 0.082f;
    return {0.205f, top, 0.795f, top + 0.075f};
}

CVector2f Normalize(HWND window, POINT point)
{
    RECT client{};
    if (!GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0) {
        return {-1.0f, -1.0f};
    }
    return {static_cast<float>(point.x) / client.right, static_cast<float>(point.y) / client.bottom};
}

std::wstring WideModel(const char* model)
{
    const std::string_view ascii(model);
    return {ascii.begin(), ascii.end()};
}

bool ContainsIgnoreCase(std::wstring_view value, std::wstring_view query)
{
    if (query.empty()) {
        return true;
    }
    const auto length = static_cast<int>(query.size());
    for (size_t offset = 0; offset + query.size() <= value.size(); ++offset) {
        if (CompareStringOrdinal(value.data() + offset, length, query.data(), length, TRUE) == CSTR_EQUAL) {
            return true;
        }
    }
    return false;
}
} // namespace

// Model IDs from the base game's spawn definitions in archives_win64/game2.arc.
const SpawnMenu::Entry SpawnMenu::catalog[] = {
    {0, L"Stria Joia", "v0502_car_solar_modernsedan_civilian_01"},
    {0, L"Windhund 4", "v0003_car_autostraad_racinghothatch_civilian_01"},
    {0, L"Verdeleon 3", "v0403_car_mugello_modernecosuper_civilian_01"},
    {0, L"Mugello Farina Duo", "v0405_car_mugello_moderncircuitracer_civilian_01"},
    {1, L"Eubus Eagle", "v2102_helicopter_eubus_utility_civilian_01"},
    {1, L"Urga U17 Akrobat", "v4600_plane_urga_privatepropeller_civilian_01"},
    {1, L"Stria Ghibli 3", "v4500_plane_solar_smallfloatprop_civilian_01"},
    {2, L"Squalo X7", "v1400_boat_mugello_spyspeedboat_civilian_01"},
    {2, L"Pescespada SS", "v1401_boat_mugello_racingboat_civilian_01"},
    {2, L"Minnow", "v1701_boat_na_smalloldfishing_civilian_01"},
    {3, L"Повстанец", "male_rebel_001"},
    {3, L"Повстанка", "female_rebel_001"},
    {3, L"Докер", "male_dock_worker_01"},
    {3, L"Фермер", "male_farmer_002_avg"},
};

void SpawnMenu::Open()
{
    m_query.clear();
    CancelClick();
    Filter();
}

void SpawnMenu::CancelClick()
{
    m_spawnPressed = false;
}

void SpawnMenu::Filter()
{
    m_results.clear();
    m_selected = -1;
    m_status = nullptr;
    for (const auto& entry : catalog) {
        if (entry.category == m_category &&
            (ContainsIgnoreCase(entry.name, m_query) || ContainsIgnoreCase(WideModel(entry.model), m_query))) {
            m_results.push_back(&entry);
        }
    }
}

void SpawnMenu::SelectCategory(int category)
{
    if (category != m_category) {
        m_category = category;
        Filter();
    }
}

void SpawnMenu::SelectAt(CVector2f point)
{
    for (int index = 0; index < categoryCount; ++index) {
        if (CategoryRect(index).Contains(point)) {
            SelectCategory(index);
            return;
        }
    }

    for (int index = 0; index < static_cast<int>(m_results.size()); ++index) {
        if (RowRect(index).Contains(point)) {
            m_selected = index;
            m_status = nullptr;
            return;
        }
    }
}

void SpawnMenu::SelectNext(int direction)
{
    if (!m_results.empty()) {
        const int last = static_cast<int>(m_results.size()) - 1;
        m_selected = m_selected < 0 && direction < 0 ? last : std::clamp(m_selected + direction, 0, last);
        m_status = nullptr;
    }
}

void SpawnMenu::SpawnSelected()
{
    if (m_selected < 0) {
        return;
    }
    const auto model = m_results[m_selected]->model;
    if (!SpawnCommand::IsRegistered(model)) {
        m_status = L"Модель пока недоступна";
        return;
    }
    m_status = SpawnCommand::SpawnAtAim(model) ? L"Запрос отправлен" : L"Спавн пока недоступен";
}

void SpawnMenu::Paste(HWND window)
{
    if (!OpenClipboard(window)) {
        return;
    }
    if (const auto data = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto text = static_cast<const wchar_t*>(GlobalLock(data))) {
            const auto capacity = GlobalSize(data) / sizeof(wchar_t);
            for (size_t index = 0; index < capacity && text[index] && m_query.size() < maxQueryLength; ++index) {
                if (text[index] >= L' ') {
                    m_query.push_back(text[index]);
                }
            }
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    Filter();
}

bool SpawnMenu::WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
        case WM_KEYDOWN:
            switch (wParam) {
                case VK_LEFT: SelectCategory((m_category + categoryCount - 1) % categoryCount); break;
                case VK_RIGHT: SelectCategory((m_category + 1) % categoryCount); break;
                case VK_UP: SelectNext(-1); break;
                case VK_DOWN: SelectNext(1); break;
                case VK_RETURN:
                    if ((lParam & (1L << 30)) == 0) {
                        SpawnSelected();
                    }
                    break;
                case 'V':
                    if (GetKeyState(VK_CONTROL) < 0 && (lParam & (1L << 30)) == 0) {
                        Paste(window);
                    }
                    break;
            }
            return true;
        case WM_CHAR:
            if (wParam == 0x7F && GetKeyState(VK_CONTROL) < 0 && !m_query.empty()) {
                m_query.clear();
                Filter();
            } else if (wParam == VK_BACK && !m_query.empty()) {
                m_query.pop_back();
                Filter();
            } else if (wParam >= L' ' && wParam != 0x7F && wParam <= 0xFFFF && m_query.size() < maxQueryLength) {
                m_query.push_back(static_cast<wchar_t>(wParam));
                Filter();
            }
            return true;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK: {
            const auto point = Normalize(window, {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            m_spawnPressed = spawnButton.Contains(point) && m_selected >= 0;
            if (!m_spawnPressed) {
                SelectAt(point);
            }
            return true;
        }
        case WM_LBUTTONUP: {
            const auto point = Normalize(window, {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            const bool activate = m_spawnPressed && spawnButton.Contains(point);
            CancelClick();
            if (activate) {
                SpawnSelected();
            }
            return true;
        }
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
            CancelClick();
            return false;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                SetCursor(nullptr);
                return true;
            }
            return false;
        default:
            return message == WM_KEYUP || (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST);
    }
}

void SpawnMenu::Draw(HWND window, jc::PrimitiveRendererImpl& renderer) const
{
    const auto graphics = Graphics::Get();
    panel.Fill(renderer, 0xF0171F2A);
    Rect{panel.left, panel.top, panel.right, panel.top + 0.004f}.Fill(renderer, 0xFF72BEEA);
    graphics->DrawString(L"Меню спавна", 0.205f, 0.167f, 0.034f, textColor);

    for (int index = 0; index < categoryCount; ++index) {
        const auto tab = CategoryRect(index);
        const bool active = index == m_category;
        tab.Fill(renderer, active ? 0xFF275370 : 0xFF26313F);
        graphics->DrawString(categories[index], tab.left + 0.012f, tab.top + 0.010f, 0.020f,
                             active ? textColor : mutedText);
    }

    search.Fill(renderer, 0xFF487E9F);
    Rect{search.left + 0.001f, search.top + 0.002f, search.right - 0.001f, search.bottom - 0.002f}
        .Fill(renderer, 0xFF101722);
    const auto searchText = m_query.empty() ? L"Поиск по названию или ID" : m_query + L"|";
    graphics->DrawClippedLine(searchText.c_str(), {search.left + 0.011f, search.top + 0.015f},
                              {search.right - 0.011f, search.bottom}, 0.022f,
                              m_query.empty() ? mutedText : textColor);

    for (int index = 0; index < static_cast<int>(m_results.size()); ++index) {
        const auto row = RowRect(index);
        const auto entry = m_results[index];
        const bool selected = index == m_selected;
        row.Fill(renderer, selected ? 0xFF21465F : 0xFF222D3A);
        graphics->DrawString(entry->name, row.left + 0.011f, row.top + 0.007f, 0.022f, textColor);
        graphics->DrawString(WideModel(entry->model).c_str(), row.left + 0.011f, row.top + 0.036f,
                             0.016f, selected ? accentText : mutedText);
    }
    if (m_results.empty()) {
        graphics->DrawString(L"Ничего не найдено", 0.215f, 0.405f, 0.022f, mutedText);
    }

    spawnButton.Fill(renderer, m_selected < 0 ? 0xFF313D4B : m_spawnPressed ? 0xFF346283 : 0xFF93D4F5);
    graphics->DrawString(L"Заспавнить", spawnButton.left + 0.010f, spawnButton.top + 0.012f, 0.020f,
                         m_selected < 0 ? mutedText : 0xFF261C11);
    graphics->DrawString(m_status ? m_status : L"↑ ↓  Выбор    ← →  Категории    Enter  Спавн",
                         0.205f, 0.773f, 0.017f, m_status ? accentText : mutedText);
    graphics->DrawString(L"F1 / Esc  Закрыть", 0.205f, 0.818f, 0.015f, mutedText);

    POINT cursor{};
    if (window && GetCursorPos(&cursor) && ScreenToClient(window, &cursor)) {
        const auto point = Normalize(window, cursor);
        if (Rect{0.0f, 0.0f, 1.0f, 1.0f}.Contains(point)) {
            const auto outline = CVector4f::FromARGB(0xFF111C26);
            const auto fill = CVector4f::FromARGB(0xFFF6F4ED);
            renderer.DebugTriangleFilled(point, {point.x + 0.013f, point.y + 0.016f},
                                         {point.x + 0.003f, point.y + 0.028f}, outline, outline, outline);
            renderer.DebugTriangleFilled({point.x + 0.0015f, point.y + 0.004f},
                                         {point.x + 0.011f, point.y + 0.016f},
                                         {point.x + 0.004f, point.y + 0.023f}, fill, fill, fill);
        }
    }
}
