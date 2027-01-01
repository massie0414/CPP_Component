// コンポーネント設計のサンプル (Win32 + Direct2D)
//
// 左側: プレイヤー、敵、壁、背景、空のEntityがあるステージ。
// 右上: どのEntityが、どのコンポーネントを持っているかの表。数字キーで付け外しできる。
// 右下: 最後に呼んだaddComponentが、1行ずつ何をしたか。
//
// Entity.h     : ComponentとEntity (addComponent / getComponent)
// Components.h : 位置、描画、当たり判定などのコンポーネント
// Game.h       : Entityの作成と更新
// Canvas.h     : Direct2Dを使う描画の補助

#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <string>
#include <type_traits>

#include "Canvas.h"
#include "Game.h"

#pragma comment(lib, "dwmapi.lib")

namespace
{
    // 画面はこの大きさを基準に設計し、ウィンドウサイズに合わせて拡大縮小する
    constexpr float kCanvasWidth = 1280.0f;
    constexpr float kCanvasHeight = 720.0f;

    // 左側のステージ
    constexpr float kStageLeft = 40.0f;
    constexpr float kStageTop = 104.0f;
    constexpr float kStageFooter = 36.0f; // ステージの下の説明欄

    // 右側のパネル
    constexpr float kPanelLeft = 580.0f;
    constexpr float kPanelWidth = 660.0f;
    constexpr float kPanelRight = kPanelLeft + kPanelWidth;
    constexpr float kPanelPadding = 14.0f;
    constexpr float kTableTop = kStageTop;
    constexpr float kTableHeight = 232.0f;
    constexpr float kTraceTop = kTableTop + kTableHeight + 8.0f;
    constexpr float kTraceHeight = kStageTop + kStageHeight + kStageFooter - kTraceTop;

    constexpr Color kBackgroundColor = Rgb(24, 27, 36);
    constexpr Color kPanelColor = Rgb(36, 41, 53);
    constexpr Color kCellColor = Rgb(48, 54, 71);
    constexpr Color kTextColor = Rgb(235, 238, 245);
    constexpr Color kSubTextColor = Rgb(160, 167, 184);
    constexpr Color kYellow = Rgb(255, 212, 90);
    constexpr Color kGreen = Rgb(122, 222, 130);
    constexpr Color kRed = Rgb(255, 122, 107);

    constexpr std::size_t kComponentCount = 5;
    constexpr std::array<const wchar_t*, kComponentCount> kComponentNames = {
        L"Transform", L"Render", L"Collider", L"Input", L"Patrol" };
    constexpr std::size_t kTransformIndex = 0;
    constexpr std::size_t kRenderIndex = 1;

    // 表のマスに短い間だけ表示する、付け外しの結果
    struct CellEffect
    {
        const wchar_t* text = L"";
        float time = 0.0f;
    };
    constexpr float kEffectTime = 1.5f;

    // 最後に呼んだaddComponentの記録
    struct Trace
    {
        std::wstring call;
        std::wstring typeName;
        std::wstring argTypes;
        std::uintptr_t address = 0;
        std::uintptr_t previousAddress = 0; // 同じ型がなければ0
        long useCount = 0;
        float time = 0.0f;
    };
    constexpr std::size_t kTraceStepCount = 5;
    constexpr float kTraceStepTime = 0.7f;

    Canvas g_canvas(kCanvasWidth, kCanvasHeight);
    Game g_game;
    KeyState g_keys = {};
    std::size_t g_selected = 0;
    std::size_t g_colorIndex = 0;
    Trace g_trace;
    std::array<std::array<CellEffect, kComponentCount>, kObjectCount> g_effects;
    std::wstring g_message;

    // 型の名前。Argsが参照なら、左辺値を渡されたことが分かるように & を付ける。
    template<typename T>
    std::wstring GetArgTypeName()
    {
        using Value = std::remove_cvref_t<T>;
        std::wstring name;
        if constexpr (std::is_same_v<Value, float>) name = L"float";
        else if constexpr (std::is_same_v<Value, Shape>) name = L"Shape";
        else if constexpr (std::is_same_v<Value, Color>) name = L"Color";
        else static_assert(sizeof(T) == 0, "型の名前を追加してください");
        if constexpr (std::is_const_v<std::remove_reference_t<T>>) name = L"const " + name;
        return std::is_lvalue_reference_v<T> ? name + L"&" : name;
    }

    std::wstring FormatAddress(std::uintptr_t address)
    {
        return std::format(L"0x{:X}", address);
    }

    // componentIndex番目の型を持っていれば、そのアドレスを返す
    std::uintptr_t GetComponentAddress(const Entity& entity, std::size_t componentIndex)
    {
        const auto getAddress = [](const auto& component) { return reinterpret_cast<std::uintptr_t>(component.get()); };
        switch (componentIndex)
        {
        case 0: return getAddress(entity.getComponent<TransformComponent>());
        case 1: return getAddress(entity.getComponent<RenderComponent>());
        case 2: return getAddress(entity.getComponent<ColliderComponent>());
        case 3: return getAddress(entity.getComponent<InputComponent>());
        case 4: return getAddress(entity.getComponent<PatrolComponent>());
        }
        return 0;
    }

    // addComponentを呼び、結果を画面に表示するために記録する
    template<typename T, typename... Args>
    void AddAndTrace(std::size_t componentIndex, const std::wstring& argsText, Args&&... args)
    {
        GameObject& object = g_game.GetObject(g_selected);
        const std::uintptr_t previousAddress = GetComponentAddress(object.entity, componentIndex);

        const std::shared_ptr<T> component = object.entity.addComponent<T>(std::forward<Args>(args)...);

        Trace trace;
        trace.typeName = std::format(L"{}Component", kComponentNames[componentIndex]);
        trace.call = std::format(L"{}.addComponent<{}>({});", object.variableName, trace.typeName, argsText);
        ((trace.argTypes += (trace.argTypes.empty() ? L"" : L", ") + GetArgTypeName<Args>()), ...);
        trace.address = reinterpret_cast<std::uintptr_t>(component.get());
        trace.previousAddress = previousAddress;
        trace.useCount = component.use_count();
        g_trace = trace;
    }

    void AddComponentAt(std::size_t componentIndex, const Color& color)
    {
        const GameObject& object = g_game.GetObject(g_selected);
        const Vector2 position = object.startPosition;
        const Vector2 size = object.size;
        switch (componentIndex)
        {
        case 0: AddAndTrace<TransformComponent>(0, L"position.x, position.y", position.x, position.y); break;
        case 1: AddAndTrace<RenderComponent>(1, L"shape, color", object.shape, color); break;
        case 2: AddAndTrace<ColliderComponent>(2, L"size.x, size.y", size.x, size.y); break;
        case 3: AddAndTrace<InputComponent>(3, L"180.0f", 180.0f); break;
        case 4: AddAndTrace<PatrolComponent>(4, L"90.0f", 90.0f); break;
        }
    }

    void RemoveComponentAt(std::size_t componentIndex)
    {
        Entity& entity = g_game.GetObject(g_selected).entity;
        switch (componentIndex)
        {
        case 0: entity.removeComponent<TransformComponent>(); break;
        case 1: entity.removeComponent<RenderComponent>(); break;
        case 2: entity.removeComponent<ColliderComponent>(); break;
        case 3: entity.removeComponent<InputComponent>(); break;
        case 4: entity.removeComponent<PatrolComponent>(); break;
        }
    }

    void ToggleComponent(std::size_t componentIndex)
    {
        constexpr std::array<const wchar_t*, kComponentCount> kAddedMessages = {
            L"位置を持った", L"描画されるようになった", L"ぶつかるようになった", L"矢印キーで動くようになった", L"左右に往復するようになった" };
        constexpr std::array<const wchar_t*, kComponentCount> kRemovedMessages = {
            L"位置がないので、描画も移動もできない", L"見えなくなった", L"すり抜けるようになった", L"矢印キーで動かなくなった", L"往復しなくなった" };

        const GameObject& object = g_game.GetObject(g_selected);
        const wchar_t* componentName = kComponentNames[componentIndex];
        if (GetComponentAddress(object.entity, componentIndex))
        {
            RemoveComponentAt(componentIndex);
            g_effects[g_selected][componentIndex] = { L"削除", kEffectTime };
            g_message = std::format(L"{}から{}を外した → {}", object.name, componentName, kRemovedMessages[componentIndex]);
            return;
        }

        AddComponentAt(componentIndex, object.color);
        g_effects[g_selected][componentIndex] = { L"追加", kEffectTime };
        const bool hasTransform = GetComponentAddress(object.entity, kTransformIndex) != 0;
        g_message = std::format(L"{}に{}を付けた → {}", object.name, componentName,
            hasTransform ? kAddedMessages[componentIndex] : L"Transformがないので、まだ働かない");
    }

    // 同じ型をもう一度追加すると、前のコンポーネントと置き換わる
    void AddRenderAgain()
    {
        constexpr std::array<Color, 4> kColors = {
            Rgb(208, 146, 255), Rgb(255, 170, 90), Rgb(110, 230, 220), Rgb(255, 150, 200) };

        const GameObject& object = g_game.GetObject(g_selected);
        AddComponentAt(kRenderIndex, kColors[g_colorIndex]);
        g_colorIndex = (g_colorIndex + 1) % kColors.size();

        const bool isReplaced = g_trace.previousAddress != 0;
        g_effects[g_selected][kRenderIndex] = { isReplaced ? L"置き換え" : L"追加", kEffectTime };
        g_message = std::format(L"{}に別の色のRenderを追加した{}", object.name, isReplaced ? L" → 前のRenderと置き換わる" : L"");
    }

    void Restart()
    {
        g_game = Game();
        g_selected = 0;
        g_colorIndex = 0;
        g_trace = {};
        g_effects = {};
        g_message = L"役割の違いは、付けたコンポーネントの違いだけ";
    }

    void Update(float deltaTime)
    {
        // ウィンドウの移動などで長く止まったときに、一度に進めすぎない
        deltaTime = std::min(deltaTime, 1.0f / 20.0f);
        g_game.Update(g_keys, deltaTime);
        g_trace.time += deltaTime;
        for (auto& row : g_effects)
        {
            for (CellEffect& effect : row)
            {
                effect.time = std::max(0.0f, effect.time - deltaTime);
            }
        }
    }

    Color Mix(const Color& a, const Color& b, float t)
    {
        return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1.0f };
    }

    void DrawStage()
    {
        const Rect stage = { kStageLeft, kStageTop, kStageWidth, kStageHeight };
        g_canvas.FillRect(kPanelColor, stage);
        g_canvas.PushClip(stage);
        g_canvas.PushOffset(kStageLeft, kStageTop);
        g_game.Draw(g_canvas);

        // 見えないコンポーネントを確認するための表示
        for (std::size_t i = 0; i < kObjectCount; ++i)
        {
            const GameObject& object = g_game.GetObject(i);
            const auto transform = object.entity.getComponent<TransformComponent>();
            if (!transform)
            {
                continue;
            }

            const float x = transform->x;
            const float y = transform->y;
            if (const auto collider = object.entity.getComponent<ColliderComponent>())
            {
                const bool isHit = collider->hitTime > 0.0f;
                g_canvas.DrawRect(isHit ? kRed : kGreen,
                    { x - collider->width * 0.5f, y - collider->height * 0.5f, collider->width, collider->height }, isHit ? 4.0f : 1.5f);
            }
            if (!object.entity.getComponent<RenderComponent>())
            {
                g_canvas.DrawLine(kSubTextColor, x - 6.0f, y, x + 6.0f, y, 1.5f);
                g_canvas.DrawLine(kSubTextColor, x, y - 6.0f, x, y + 6.0f, 1.5f);
            }

            const bool isSelected = i == g_selected;
            g_canvas.DrawText(isSelected ? std::format(L"▼ {}", object.name) : object.name,
                x, y - object.size.y * 0.5f - 24.0f, 13.0f, isSelected ? kYellow : kSubTextColor,
                Align::Center, isSelected ? Font::Bold : Font::Normal);
        }
        g_canvas.PopOffset();
        g_canvas.PopClip();

        const float footerTop = kStageTop + kStageHeight;
        g_canvas.FillRect(kCellColor, { kStageLeft, footerTop, kStageWidth, kStageFooter });
        g_canvas.DrawText(g_message, kStageLeft + kPanelPadding, footerTop + 7.0f, 15.0f, kTextColor);
    }

    void DrawTable()
    {
        constexpr float kHeaderTop = kTableTop + 42.0f;
        constexpr float kRowsTop = kTableTop + 65.0f;
        constexpr float kRowHeight = 32.0f;
        constexpr float kCellsLeft = kPanelLeft + 136.0f;
        constexpr float kCellWidth = 102.0f;

        g_canvas.FillRect(kPanelColor, { kPanelLeft, kTableTop, kPanelWidth, kTableHeight });
        g_canvas.DrawText(L"Entityが持つコンポーネント", kPanelLeft + kPanelPadding, kTableTop + 8.0f, 18.0f, kTextColor, Align::Left, Font::Bold);
        g_canvas.DrawText(L"マスの文字 = アドレスの下4桁", kPanelRight - kPanelPadding, kTableTop + 12.0f, 14.0f, kSubTextColor, Align::Right);

        for (std::size_t i = 0; i < kComponentCount; ++i)
        {
            g_canvas.DrawText(std::format(L"{}: {}", i + 1, kComponentNames[i]),
                kCellsLeft + kCellWidth * (static_cast<float>(i) + 0.5f), kHeaderTop, 13.0f, kSubTextColor, Align::Center);
        }

        for (std::size_t row = 0; row < kObjectCount; ++row)
        {
            const GameObject& object = g_game.GetObject(row);
            const float y = kRowsTop + static_cast<float>(row) * kRowHeight;
            const bool isSelected = row == g_selected;
            if (isSelected)
            {
                g_canvas.DrawRect(kYellow, { kPanelLeft + 6.0f, y, kPanelWidth - 12.0f, kRowHeight }, 2.0f);
            }
            g_canvas.DrawText(object.name, kPanelLeft + kPanelPadding + 4.0f, y + 5.0f, 15.0f,
                isSelected ? kYellow : object.color, Align::Left, Font::Bold);

            for (std::size_t i = 0; i < kComponentCount; ++i)
            {
                const std::uintptr_t address = GetComponentAddress(object.entity, i);
                const CellEffect& effect = g_effects[row][i];
                const Rect cell = { kCellsLeft + kCellWidth * static_cast<float>(i) + 2.0f, y + 4.0f, kCellWidth - 4.0f, kRowHeight - 8.0f };
                const float centerX = cell.x + cell.width * 0.5f;
                g_canvas.FillRect(address ? object.color : kCellColor, cell);
                if (effect.time > 0.0f)
                {
                    g_canvas.DrawRect(Mix(kPanelColor, kTextColor, effect.time / kEffectTime), cell, 3.0f);
                    g_canvas.DrawText(effect.text, centerX, y + 6.0f, 13.0f, address ? kBackgroundColor : kTextColor, Align::Center, Font::Bold);
                }
                else if (address)
                {
                    g_canvas.DrawText(std::format(L"{:04X}", address & 0xFFFF), centerX, y + 8.0f, 14.0f, kBackgroundColor, Align::Center, Font::Code);
                }
            }
        }
    }

    void DrawTrace()
    {
        constexpr float kStepsTop = kTraceTop + 58.0f;
        constexpr float kStepHeight = 42.0f;
        constexpr std::array<const wchar_t*, kTraceStepCount> kCode = {
            L"template<typename T, typename... Args>",
            L"std::shared_ptr<T> addComponent(Args&&... args)",
            L"auto comp = std::make_shared<T>(std::forward<Args>(args)...);",
            L"components[typeid(T)] = comp;",
            L"return comp;",
        };

        g_canvas.FillRect(kPanelColor, { kPanelLeft, kTraceTop, kPanelWidth, kTraceHeight });
        g_canvas.DrawText(L"最後に呼んだaddComponent", kPanelLeft + kPanelPadding, kTraceTop + 6.0f, 16.0f, kTextColor, Align::Left, Font::Bold);

        const bool hasTrace = !g_trace.call.empty();
        g_canvas.DrawText(hasTrace ? g_trace.call : L"1～5キーでコンポーネントを付けると、ここに実行内容を表示します",
            kPanelLeft + kPanelPadding, kTraceTop + 33.0f, 14.0f, hasTrace ? kYellow : kSubTextColor, Align::Left,
            hasTrace ? Font::Code : Font::Normal);

        std::array<std::wstring, kTraceStepCount> details;
        if (hasTrace)
        {
            const std::wstring address = FormatAddress(g_trace.address);
            details = {
                std::format(L"T = {}、Args = {}", g_trace.typeName, g_trace.argTypes),
                std::format(L"戻り値の型は std::shared_ptr<{}>", g_trace.typeName),
                std::format(L"引数をコンストラクタへ渡して生成: {}", address),
                g_trace.previousAddress
                    ? std::format(L"同じ型があるので置き換え: {} → {}", FormatAddress(g_trace.previousAddress), address)
                    : std::format(L"{} をキーにして新しく登録", g_trace.typeName),
                std::format(L"Entityと呼び出し側で共有: use_count = {}", g_trace.useCount),
            };
        }

        // 1行ずつ順番に進め、最後まで進んだらすべて表示したままにする
        const std::size_t current = static_cast<std::size_t>(g_trace.time / kTraceStepTime);
        for (std::size_t i = 0; i < kTraceStepCount; ++i)
        {
            const float y = kStepsTop + static_cast<float>(i) * kStepHeight;
            const bool isDone = hasTrace && i <= current;
            if (hasTrace && i == current)
            {
                g_canvas.FillRect(kCellColor, { kPanelLeft + 6.0f, y, kPanelWidth - 12.0f, kStepHeight - 2.0f });
                g_canvas.FillRect(kYellow, { kPanelLeft + 6.0f, y, 3.0f, kStepHeight - 2.0f });
            }
            g_canvas.DrawText(std::to_wstring(i + 1), kPanelLeft + kPanelPadding + 4.0f, y + 2.0f, 14.0f,
                isDone ? kYellow : kSubTextColor, Align::Left, Font::Code);
            g_canvas.DrawText(kCode[i], kPanelLeft + kPanelPadding + 24.0f, y + 2.0f, 14.0f,
                isDone ? kTextColor : kSubTextColor, Align::Left, Font::Code);
            if (isDone)
            {
                g_canvas.DrawText(details[i], kPanelLeft + kPanelPadding + 24.0f, y + 19.0f, 13.0f, kGreen);
            }
        }
    }

    void Draw()
    {
        g_canvas.DrawText(L"コンポーネント設計のサンプル", kStageLeft, 16.0f, 28.0f, kTextColor, Align::Left, Font::Bold);
        g_canvas.DrawText(L"Entityに部品（コンポーネント）を付け外しすると、できることが変わります。",
            kStageLeft, 62.0f, 16.0f, kSubTextColor);

        DrawStage();
        DrawTable();
        DrawTrace();

        g_canvas.DrawText(L"Tab: Entityを選ぶ      1～5: 選んだEntityのコンポーネントを付ける / 外す      C: 別の色のRenderをもう一度追加",
            kStageLeft, 640.0f, 15.0f, kSubTextColor);
        g_canvas.DrawText(L"矢印キー: Inputを持つEntityの移動      R: 最初から      Esc: 終了      緑の枠: Collider（ぶつかると赤）",
            kStageLeft, 668.0f, 15.0f, kSubTextColor);
    }

    void OnPaint(HWND hwnd)
    {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        if (g_canvas.Begin(hwnd, kBackgroundColor))
        {
            Draw();
            g_canvas.End();
        }
        EndPaint(hwnd, &ps);
    }

    // 押している間だけ有効なキー
    void SetKeyState(WPARAM key, bool isDown)
    {
        switch (key)
        {
        case VK_LEFT: g_keys.left = isDown; break;
        case VK_RIGHT: g_keys.right = isDown; break;
        case VK_UP: g_keys.up = isDown; break;
        case VK_DOWN: g_keys.down = isDown; break;
        }
    }

    void OnKeyDown(HWND hwnd, WPARAM key)
    {
        SetKeyState(key, true);

        if (key >= '1' && key < '1' + kComponentCount)
        {
            ToggleComponent(key - '1');
            return;
        }

        switch (key)
        {
        case VK_TAB:
            g_selected = (g_selected + 1) % kObjectCount;
            g_message = std::format(L"{}を選んだ", g_game.GetObject(g_selected).name);
            break;
        case 'C':
            AddRenderAgain();
            break;
        case 'R':
            Restart();
            break;
        case VK_ESCAPE:
            DestroyWindow(hwnd);
            break;
        }
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_KEYDOWN:
            if ((HIWORD(lParam) & KF_REPEAT) == 0)
            {
                OnKeyDown(hwnd, wParam);
            }
            return 0;
        case WM_KEYUP:
            SetKeyState(wParam, false);
            return 0;
        case WM_KILLFOCUS:
            g_keys = {}; // 離したことが通知されないので、すべて離した扱いにする
            return 0;
        case WM_PAINT:
            OnPaint(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1; // 背景もDirect2Dで描くので消去しない
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    HWND CreateMainWindow(HINSTANCE instance)
    {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"ComponentSampleWindow";
        if (!RegisterClassExW(&wc))
        {
            return nullptr;
        }

        // 描画領域が1280x720 (画面の拡大率を考慮) になるウィンドウサイズを求める
        const UINT dpi = GetDpiForSystem();
        RECT rect = { 0, 0,
            MulDiv(static_cast<int>(kCanvasWidth), dpi, 96),
            MulDiv(static_cast<int>(kCanvasHeight), dpi, 96) };
        AdjustWindowRectExForDpi(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);

        return CreateWindowExW(0, wc.lpszClassName, L"コンポーネント設計のサンプル", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
            nullptr, nullptr, instance, nullptr);
    }

    int RunMainLoop(HWND hwnd)
    {
        using Clock = std::chrono::steady_clock;
        auto previousTime = Clock::now();

        while (true)
        {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                if (msg.message == WM_QUIT)
                {
                    return static_cast<int>(msg.wParam);
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }

            // 前のフレームからの経過秒数
            const auto currentTime = Clock::now();
            const float deltaTime = std::chrono::duration<float>(currentTime - previousTime).count();
            previousTime = currentTime;

            Update(deltaTime);
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateWindow(hwnd);

            // 画面の更新タイミングまで待つ。更新が速い画面では、約60 FPSになるまで続けて待つ。
            do
            {
                if (FAILED(DwmFlush()))
                {
                    Sleep(1);
                }
            } while (std::chrono::duration<double, std::milli>(Clock::now() - currentTime).count() < 1000.0 / 60.0 * 0.8);
        }
    }
}

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int showCommand)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    if (!g_canvas.Initialize())
    {
        return 1;
    }

    Restart();

    const HWND hwnd = CreateMainWindow(instance);
    if (!hwnd)
    {
        return 1;
    }
    ShowWindow(hwnd, showCommand);
    return RunMainLoop(hwnd);
}
