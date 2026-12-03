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

constexpr const wchar_t* categories[] = {L"Машины", L"Авиация", L"Лодки", L"NPC",
                                         L"Оружие", L"Животные", L"Объекты"};
constexpr int categoryCount = static_cast<int>(std::size(categories));
constexpr int rowsPerPage = 4;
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
    constexpr float gap = 0.006f;
    constexpr float step = (search.right - search.left + gap) / categoryCount;
    const float left = search.left + index * step;
    return {left, 0.236f, left + step - gap, 0.286f};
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
    m_firstVisible = 0;
    m_wheelRemainder = 0;
    m_status = nullptr;
    CancelClick();
    for (size_t index = 0; index < catalogSize; ++index) {
        const auto& entry = catalog[index];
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

    for (int index = 0; index < VisibleCount(); ++index) {
        if (RowRect(index).Contains(point)) {
            m_selected = m_firstVisible + index;
            m_status = nullptr;
            return;
        }
    }
}

void SpawnMenu::SelectNext(int direction)
{
    if (m_results.empty()) {
        return;
    }
    if (m_selected < 0) {
        m_selected = direction < 0 ? m_firstVisible + VisibleCount() - 1 : m_firstVisible;
    } else {
        m_selected = std::clamp(m_selected + direction, 0, static_cast<int>(m_results.size()) - 1);
        m_firstVisible = std::clamp(m_firstVisible, m_selected - rowsPerPage + 1, m_selected);
    }
    m_status = nullptr;
    CancelClick();
}

int SpawnMenu::VisibleCount() const
{
    return std::min(rowsPerPage, static_cast<int>(m_results.size()) - m_firstVisible);
}

void SpawnMenu::ScrollRows(int rows)
{
    const int lastPage = std::max(0, static_cast<int>(m_results.size()) - rowsPerPage);
    const int first = std::clamp(m_firstVisible + rows, 0, lastPage);
    if (first == m_firstVisible) {
        return;
    }
    m_firstVisible = first;
    if (m_selected < first || m_selected >= first + VisibleCount()) {
        m_selected = -1;
        m_status = nullptr;
    }
    CancelClick();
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
                case VK_PRIOR: ScrollRows(-rowsPerPage); break;
                case VK_NEXT: ScrollRows(rowsPerPage); break;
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
        case WM_MOUSEWHEEL: {
            m_wheelRemainder += GET_WHEEL_DELTA_WPARAM(wParam);
            const int steps = m_wheelRemainder / WHEEL_DELTA;
            m_wheelRemainder %= WHEEL_DELTA;
            ScrollRows(-3 * steps);
            return true;
        }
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
    static_assert(categoryCount == CategoryCount, "Each spawn category needs a tab label");
    const auto graphics = Graphics::Get();
    panel.Fill(renderer, 0xF0171F2A);
    Rect{panel.left, panel.top, panel.right, panel.top + 0.004f}.Fill(renderer, 0xFF72BEEA);
    graphics->DrawString(L"Меню спавна", 0.205f, 0.167f, 0.034f, textColor);

    for (int index = 0; index < categoryCount; ++index) {
        const auto tab = CategoryRect(index);
        const bool active = index == m_category;
        tab.Fill(renderer, active ? 0xFF275370 : 0xFF26313F);
        graphics->DrawString(categories[index], tab.left + 0.007f, tab.top + 0.011f, 0.019f,
                             active ? textColor : mutedText);
    }

    search.Fill(renderer, 0xFF487E9F);
    Rect{search.left + 0.001f, search.top + 0.002f, search.right - 0.001f, search.bottom - 0.002f}
        .Fill(renderer, 0xFF101722);
    const auto searchText = m_query.empty() ? L"Поиск по названию или ID" : m_query + L"|";
    graphics->DrawClippedLine(searchText.c_str(), {search.left + 0.011f, search.top + 0.015f},
                              {search.right - 0.011f, search.bottom}, 0.022f,
                              m_query.empty() ? mutedText : textColor);

    const int count = VisibleCount();
    for (int slot = 0; slot < count; ++slot) {
        const int index = m_firstVisible + slot;
        const auto row = RowRect(slot);
        const auto entry = m_results[index];
        const bool selected = index == m_selected;
        row.Fill(renderer, selected ? 0xFF21465F : 0xFF222D3A);
        graphics->DrawString(entry->name, row.left + 0.011f, row.top + 0.007f, 0.022f, textColor);
        graphics->DrawString(WideModel(entry->model).c_str(), row.left + 0.011f, row.top + 0.036f,
                             0.016f, selected ? accentText : mutedText);
    }
    const bool scrollable = m_results.size() > rowsPerPage;
    if (count == 0) {
        graphics->DrawString(L"Ничего не найдено", 0.215f, 0.405f, 0.022f, mutedText);
    } else if (scrollable) {
        const auto range = std::to_wstring(m_firstVisible + 1) + L"–" + std::to_wstring(m_firstVisible + count) +
                           L" из " + std::to_wstring(m_results.size());
        graphics->DrawString(range.c_str(), 0.722f, 0.369f, 0.014f, mutedText);

        const Rect track{0.801f, RowRect(0).top, 0.805f, RowRect(rowsPerPage - 1).bottom};
        const float rowFraction = (track.bottom - track.top) / static_cast<float>(m_results.size());
        const float thumbTop = track.top + rowFraction * m_firstVisible;
        track.Fill(renderer, 0xFF26313F);
        Rect{track.left, thumbTop, track.right, thumbTop + rowFraction * count}.Fill(renderer, 0xFF487E9F);
    }

    spawnButton.Fill(renderer, m_selected < 0 ? 0xFF313D4B : m_spawnPressed ? 0xFF346283 : 0xFF93D4F5);
    graphics->DrawString(L"Заспавнить", spawnButton.left + 0.010f, spawnButton.top + 0.012f, 0.020f,
                         m_selected < 0 ? mutedText : 0xFF261C11);
    graphics->DrawString(m_status ? m_status : L"↑ ↓  Выбор    ← →  Категории    Enter  Спавн",
                         0.205f, 0.773f, 0.017f, m_status ? accentText : mutedText);
    graphics->DrawString(L"F1 / Esc  Закрыть", 0.205f, 0.818f, 0.015f, mutedText);
    if (scrollable) {
        graphics->DrawString(L"Колесо / PgUp / PgDn  Прокрутка", 0.338f, 0.818f, 0.015f, mutedText);
    }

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
