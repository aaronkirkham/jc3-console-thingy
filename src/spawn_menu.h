#pragma once

#include <Windows.h>

#include <string>
#include <vector>

#include "vector.h"

namespace jc
{
class PrimitiveRendererImpl;
}

class SpawnMenu
{
  public:
    void Open();
    void CancelClick();
    void Draw(HWND window, jc::PrimitiveRendererImpl& renderer) const;
    bool WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

  private:
    enum Category { Ground, Aircraft, Boats, Npc, Weapons, Animals, Objects, CategoryCount };

    struct Entry {
        Category category;
        const wchar_t* name;
        const char* model;
    };

    static const Entry catalog[];
    static const size_t catalogSize;

    void Filter();
    void SelectCategory(int category);
    void SelectAt(CVector2f point);
    void SelectNext(int direction);
    int VisibleCount() const;
    void ScrollRows(int rows);
    void SpawnSelected();
    void Paste(HWND window);

    int m_category = Ground;
    int m_selected = -1;
    int m_firstVisible = 0;
    int m_wheelRemainder = 0;
    bool m_spawnPressed = false;
    std::wstring m_query;
    std::vector<const Entry*> m_results;
    const wchar_t* m_status = nullptr;
};
