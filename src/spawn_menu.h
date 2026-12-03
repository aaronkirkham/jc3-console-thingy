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
    struct Entry {
        int category;
        const wchar_t* name;
        const char* model;
    };

    static const Entry catalog[];

    void Filter();
    void SelectCategory(int category);
    void SelectAt(CVector2f point);
    void SelectNext(int direction);
    void SpawnSelected();
    void Paste(HWND window);

    int m_category = 0;
    int m_selected = -1;
    bool m_spawnPressed = false;
    std::wstring m_query;
    std::vector<const Entry*> m_results;
    const wchar_t* m_status = nullptr;
};
