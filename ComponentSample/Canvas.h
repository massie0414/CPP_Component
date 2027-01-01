#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <initializer_list>
#include <map>
#include <string>
#include <tuple>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

using Color = D2D1_COLOR_F;

constexpr Color Rgb(int r, int g, int b)
{
    return { static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f, 1.0f };
}

struct Rect
{
    float x;
    float y;
    float width;
    float height;
};

enum class Align
{
    Left,
    Center,
    Right,
};

enum class Font
{
    Normal,
    Bold,
    Code, // ソースコード用の等幅フォント
};

// Direct2DとDirectWriteを使う描画の補助
class Canvas
{
public:
    // 座標は常にwidth x heightを基準にし、ウィンドウサイズに合わせて拡大縮小する
    Canvas(float width, float height)
        : width_(width), height_(height)
    {
    }

    bool Initialize()
    {
        return SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory_.GetAddressOf()))
            && SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(writeFactory_.GetAddressOf())));
    }

    // falseを返したら、そのフレームは描画できない
    bool Begin(HWND hwnd, const Color& background)
    {
        RECT rect;
        GetClientRect(hwnd, &rect);
        const D2D1_SIZE_U size = D2D1::SizeU(static_cast<UINT32>(rect.right), static_cast<UINT32>(rect.bottom));
        if (size.width == 0 || size.height == 0)
        {
            return false;
        }

        if (!target_)
        {
            // 待ち時間はメインループのDwmFlushに任せるので、表示のときは待たない
            if (FAILED(factory_->CreateHwndRenderTarget(
                D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), 96.0f, 96.0f),
                D2D1::HwndRenderTargetProperties(hwnd, size, D2D1_PRESENT_OPTIONS_IMMEDIATELY), &target_))
                || FAILED(target_->CreateSolidColorBrush(background, &brush_)))
            {
                ReleaseTarget();
                return false;
            }
            target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        }
        else if (target_->GetPixelSize().width != size.width || target_->GetPixelSize().height != size.height)
        {
            if (FAILED(target_->Resize(size)))
            {
                ReleaseTarget();
                return false;
            }
        }

        // 縦横比を保って中央に表示する
        const float windowWidth = static_cast<float>(size.width);
        const float windowHeight = static_cast<float>(size.height);
        const float scale = std::min(windowWidth / width_, windowHeight / height_);
        target_->BeginDraw();
        target_->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale)
            * D2D1::Matrix3x2F::Translation((windowWidth - width_ * scale) * 0.5f, (windowHeight - height_ * scale) * 0.5f));
        target_->Clear(background);
        return true;
    }

    void End()
    {
        if (FAILED(target_->EndDraw()))
        {
            ReleaseTarget(); // 次のフレームで作り直す
        }
    }

    void FillRect(const Color& color, const Rect& rect)
    {
        brush_->SetColor(color);
        target_->FillRectangle(ToRectF(rect), brush_.Get());
    }

    void FillCircle(const Color& color, float x, float y, float radius)
    {
        brush_->SetColor(color);
        target_->FillEllipse(D2D1::Ellipse({ x, y }, radius, radius), brush_.Get());
    }

    void DrawLine(const Color& color, float x0, float y0, float x1, float y1, float thickness)
    {
        brush_->SetColor(color);
        target_->DrawLine({ x0, y0 }, { x1, y1 }, brush_.Get(), thickness);
    }

    // xは、alignに応じて文字列の左端、中央、右端になる
    void DrawText(const std::wstring& text, float x, float y, float size, const Color& color,
        Align align = Align::Left, Font font = Font::Normal)
    {
        IDWriteTextFormat* format = GetTextFormat(size, align, font);
        if (!format)
        {
            return;
        }
        constexpr float kMaxWidth = 2000.0f;
        const float left = align == Align::Left ? x
            : align == Align::Center ? x - kMaxWidth * 0.5f
            : x - kMaxWidth;
        brush_->SetColor(color);
        target_->DrawText(text.c_str(), static_cast<UINT32>(text.size()), format,
            D2D1::RectF(left, y, left + kMaxWidth, y + size * 2.0f), brush_.Get());
    }

    void DrawRect(const Color& color, const Rect& rect, float thickness)
    {
        brush_->SetColor(color);
        target_->DrawRectangle(ToRectF(rect), brush_.Get(), thickness);
    }

    void FillPolygon(const Color& color, std::initializer_list<D2D1_POINT_2F> points)
    {
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(factory_->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink)))
        {
            return;
        }
        sink->BeginFigure(*points.begin(), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(points.begin() + 1, static_cast<UINT32>(points.size() - 1));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (SUCCEEDED(sink->Close()))
        {
            brush_->SetColor(color);
            target_->FillGeometry(geometry.Get(), brush_.Get());
        }
    }

    // PopClipを呼ぶまで、rectの外側には描かない
    void PushClip(const Rect& rect)
    {
        target_->PushAxisAlignedClip(ToRectF(rect), D2D1_ANTIALIAS_MODE_ALIASED);
    }

    void PopClip()
    {
        target_->PopAxisAlignedClip();
    }

    // PopOffsetを呼ぶまで、座標の原点を(x, y)に移す
    void PushOffset(float x, float y)
    {
        target_->GetTransform(&savedTransform_);
        target_->SetTransform(D2D1::Matrix3x2F::Translation(x, y) * *D2D1::Matrix3x2F::ReinterpretBaseType(&savedTransform_));
    }

    void PopOffset()
    {
        target_->SetTransform(savedTransform_);
    }

private:
    static D2D1_RECT_F ToRectF(const Rect& rect)
    {
        return { rect.x, rect.y, rect.x + rect.width, rect.y + rect.height };
    }

    void ReleaseTarget()
    {
        brush_.Reset();
        target_.Reset();
    }

    // 書式は毎回作ると遅いので、作ったものを使い回す
    IDWriteTextFormat* GetTextFormat(float size, Align align, Font font)
    {
        auto& format = textFormats_[{ size, align, font }];
        if (!format && SUCCEEDED(writeFactory_->CreateTextFormat(font == Font::Code ? L"Consolas" : L"Yu Gothic UI", nullptr,
            font == Font::Bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"ja-jp", &format)))
        {
            format->SetTextAlignment(align == Align::Left ? DWRITE_TEXT_ALIGNMENT_LEADING
                : align == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER
                : DWRITE_TEXT_ALIGNMENT_TRAILING);
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        return format.Get();
    }

    float width_;
    float height_;
    Microsoft::WRL::ComPtr<ID2D1Factory> factory_;
    Microsoft::WRL::ComPtr<IDWriteFactory> writeFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> target_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
    D2D1_MATRIX_3X2_F savedTransform_ = {};
    std::map<std::tuple<float, Align, Font>, Microsoft::WRL::ComPtr<IDWriteTextFormat>> textFormats_;
};
