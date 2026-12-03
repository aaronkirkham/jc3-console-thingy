#pragma once

#include <d3d11.h>

#include <CFW1StateSaver.h>
#include <FW1FontWrapper.h>
#include <codecvt>

#include "game/device.h"
#include "singleton.h"
#include "vector.h"

class Graphics : public Singleton<Graphics>
{
  private:
    bool                           m_ready   = false;
    jc::HDevice_t*                 m_device  = nullptr;
    ID3D11DeviceContext*           m_context = nullptr;
    IFW1FontWrapper*               m_font    = nullptr;
    FW1FontWrapper::CFW1StateSaver m_state{};
    bool                           m_restoreState = false;

  public:
    Graphics()  = default;
    ~Graphics() = default;

    void Shutdown()
    {
        m_ready = false;
        m_state.releaseSavedState();

        if (m_context) {
            m_context->Release();
        }

        if (m_font) {
            m_font->Release();
        }
    }

    void BeginDraw(jc::HDevice_t* device)
    {
        if (!m_ready && device) {
            IFW1Factory* factory = nullptr;
            auto         hr      = FW1CreateFactory(FW1_VERSION, &factory);

            if (SUCCEEDED(hr) && factory) {
                FW1_FONTWRAPPERCREATEPARAMS createParams{};
                createParams.GlyphSheetWidth                 = 512;
                createParams.GlyphSheetHeight                = 512;
                createParams.MaxGlyphCountPerSheet           = 2048;
                createParams.SheetMipLevels                  = 1;
                createParams.AnisotropicFiltering            = FALSE;
                createParams.MaxGlyphWidth                   = 384;
                createParams.MaxGlyphHeight                  = 384;
                createParams.DisableGeometryShader           = FALSE;
                createParams.VertexBufferSize                = 0;
                createParams.DefaultFontParams.pszFontFamily = L"Arial";
                createParams.DefaultFontParams.FontWeight    = DWRITE_FONT_WEIGHT_SEMI_BOLD;
                createParams.DefaultFontParams.FontStyle     = DWRITE_FONT_STYLE_NORMAL;
                createParams.DefaultFontParams.FontStretch   = DWRITE_FONT_STRETCH_NORMAL;
                createParams.DefaultFontParams.pszLocale     = L"";

                hr = factory->CreateFontWrapper(device->m_device, nullptr, &createParams, &m_font);

                if (SUCCEEDED(hr)) {
                    m_ready  = true;
                    m_device = device;
                    device->m_device->GetImmediateContext(&m_context);
                }

                factory->Release();
            }
        }

        // save the current state
        if (m_context) {
            m_restoreState = SUCCEEDED(m_state.saveCurrentState(m_context));
        }
    }

    void EndDraw()
    {
        if (m_restoreState) {
            m_state.restoreSavedState();
        }
    }

    void DrawString(const std::string& str, float x, float y, float size, uint32_t color)
    {
        std::wstring_convert<std::codecvt<wchar_t, char, std::mbstate_t>> converter;
        DrawString(converter.from_bytes(str).c_str(), x, y, size, color);
    }

    void DrawString(const wchar_t* str, float x, float y, float size, uint32_t color)
    {
        if (!m_ready || !m_context) {
            return;
        }

        x    = (x * m_device->m_screenWidth);
        y    = (y * m_device->m_screenHeight);
        size = (size * m_device->m_screenHeight);

        m_font->DrawString(m_context, str, size, x, y, color, 0);
    }

    void DrawClippedLine(const wchar_t* str, CVector2f topLeft, CVector2f bottomRight, float size, uint32_t color)
    {
        if (!m_ready || !m_context) {
            return;
        }

        const auto width = m_device->m_screenWidth;
        const auto height = m_device->m_screenHeight;
        const FW1_RECTF bounds{topLeft.x * width, topLeft.y * height, bottomRight.x * width, bottomRight.y * height};
        const float pixels = size * height;
        const FW1_RECTF origin{bounds.Left, bounds.Top, bounds.Left, bounds.Top};
        const auto text = m_font->MeasureString(str, nullptr, pixels, &origin, FW1_NOWORDWRAP);
        const UINT alignment = text.Right > bounds.Right ? FW1_RIGHT : FW1_LEFT;
        m_font->DrawString(m_context, str, nullptr, pixels, &bounds, color, &bounds, nullptr,
                           alignment | FW1_NOWORDWRAP | FW1_CLIPRECT);
    }

    void DrawStringPX(const std::string& str, float x, float y, float size, uint32_t color)
    {
        if (!m_ready || !m_context) {
            return;
        }

        std::wstring_convert<std::codecvt<wchar_t, char, std::mbstate_t>> converter;
        m_font->DrawString(m_context, converter.from_bytes(str).c_str(), size, x, y, color, 0);
    }
};
