#pragma once

#include "Canvas.h"
#include "Entity.h"

struct KeyState
{
    bool left;
    bool right;
    bool up;
    bool down;
};

struct Vector2
{
    float x;
    float y;
};

// 位置
struct TransformComponent : Component
{
    TransformComponent(float startX, float startY)
        : x(startX), y(startY)
    {
    }

    void translate(float dx, float dy)
    {
        x += dx;
        y += dy;
    }

    float x;
    float y;
};

enum class Shape
{
    Ship,
    Monster,
    Wall,
    House,
    Diamond,
};

// 描画
struct RenderComponent : Component
{
    RenderComponent(Shape renderShape, const Color& renderColor)
        : shape(renderShape), color(renderColor)
    {
    }

    void draw(Canvas& canvas, float x, float y) const
    {
        constexpr Color kDark = Rgb(24, 27, 36);
        switch (shape)
        {
        case Shape::Ship:
            canvas.FillPolygon(color, { { x, y - 22.0f }, { x + 20.0f, y + 20.0f }, { x, y + 11.0f }, { x - 20.0f, y + 20.0f } });
            break;
        case Shape::Monster:
            canvas.FillCircle(color, x, y, 21.0f);
            canvas.FillCircle(kDark, x - 7.0f, y - 4.0f, 3.5f);
            canvas.FillCircle(kDark, x + 7.0f, y - 4.0f, 3.5f);
            break;
        case Shape::Wall:
            canvas.FillRect(color, { x - 22.0f, y - 80.0f, 44.0f, 160.0f });
            for (float lineY = y - 48.0f; lineY < y + 80.0f; lineY += 32.0f)
            {
                canvas.DrawLine(kDark, x - 22.0f, lineY, x + 22.0f, lineY, 2.0f);
            }
            break;
        case Shape::House:
            canvas.FillPolygon(color, { { x, y - 50.0f }, { x + 56.0f, y - 6.0f }, { x - 56.0f, y - 6.0f } });
            canvas.FillRect(color, { x - 42.0f, y - 6.0f, 84.0f, 56.0f });
            canvas.FillRect(kDark, { x - 11.0f, y + 16.0f, 22.0f, 34.0f });
            break;
        case Shape::Diamond:
            canvas.FillPolygon(color, { { x, y - 22.0f }, { x + 22.0f, y }, { x, y + 22.0f }, { x - 22.0f, y } });
            break;
        }
    }

    Shape shape;
    Color color;
};

// 当たり判定。Transformの位置を中心とする長方形。
struct ColliderComponent : Component
{
    ColliderComponent(float colliderWidth, float colliderHeight)
        : width(colliderWidth), height(colliderHeight)
    {
    }

    float width;
    float height;
    float hitTime = 0.0f; // ぶつかったことを画面に示す残り時間
};

// 矢印キーでの移動
struct InputComponent : Component
{
    explicit InputComponent(float moveSpeed)
        : speed(moveSpeed)
    {
    }

    Vector2 getMovement(const KeyState& keys, float deltaTime) const
    {
        const float x = static_cast<float>(keys.right) - static_cast<float>(keys.left);
        const float y = static_cast<float>(keys.down) - static_cast<float>(keys.up);
        const float scale = (x != 0.0f && y != 0.0f) ? 0.7071f : 1.0f; // 斜めでも同じ速さにする
        return { x * scale * speed * deltaTime, y * scale * speed * deltaTime };
    }

    float speed;
};

// 左右の往復
struct PatrolComponent : Component
{
    explicit PatrolComponent(float moveSpeed)
        : speed(moveSpeed)
    {
    }

    Vector2 getMovement(float deltaTime) const
    {
        return { speed * deltaTime, 0.0f };
    }

    void turnBack()
    {
        speed = -speed;
    }

    float speed;
};
