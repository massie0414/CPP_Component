#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "Components.h"

constexpr float kStageWidth = 520.0f;
constexpr float kStageHeight = 480.0f;

// Entityと、コンポーネントを作るときに使う初期値
struct GameObject
{
    const wchar_t* name;
    const wchar_t* variableName; // 画面に表示するコードでの変数名
    Vector2 startPosition;
    Shape shape;
    Color color;
    Vector2 size;
    Entity entity;
};

constexpr std::size_t kObjectCount = 5;

class Game
{
public:
    Game()
    {
        // 違いは、どのコンポーネントを付けるかだけ。プレイヤーや壁というクラスは作らない。
        GameObject& player = objects_[0];
        player.entity.addComponent<TransformComponent>(player.startPosition.x, player.startPosition.y);
        player.entity.addComponent<RenderComponent>(player.shape, player.color);
        player.entity.addComponent<ColliderComponent>(player.size.x, player.size.y);
        player.entity.addComponent<InputComponent>(180.0f);

        GameObject& enemy = objects_[1];
        enemy.entity.addComponent<TransformComponent>(enemy.startPosition.x, enemy.startPosition.y);
        enemy.entity.addComponent<RenderComponent>(enemy.shape, enemy.color);
        enemy.entity.addComponent<ColliderComponent>(enemy.size.x, enemy.size.y);
        enemy.entity.addComponent<PatrolComponent>(90.0f);

        GameObject& wall = objects_[2];
        wall.entity.addComponent<TransformComponent>(wall.startPosition.x, wall.startPosition.y);
        wall.entity.addComponent<RenderComponent>(wall.shape, wall.color);
        wall.entity.addComponent<ColliderComponent>(wall.size.x, wall.size.y);

        GameObject& background = objects_[3];
        background.entity.addComponent<TransformComponent>(background.startPosition.x, background.startPosition.y);
        background.entity.addComponent<RenderComponent>(background.shape, background.color);

        // objects_[4]には何も付けない
    }

    GameObject& GetObject(std::size_t index)
    {
        return objects_[index];
    }

    void Update(const KeyState& keys, float deltaTime)
    {
        for (GameObject& object : objects_)
        {
            if (auto collider = object.entity.getComponent<ColliderComponent>())
            {
                collider->hitTime = std::max(0.0f, collider->hitTime - deltaTime);
            }
            if (auto input = object.entity.getComponent<InputComponent>())
            {
                const Vector2 movement = input->getMovement(keys, deltaTime);
                Move(object, { movement.x, 0.0f }); // 縦横を分けると、壁に沿って動ける
                Move(object, { 0.0f, movement.y });
            }
            if (auto patrol = object.entity.getComponent<PatrolComponent>())
            {
                if (!Move(object, patrol->getMovement(deltaTime)))
                {
                    patrol->turnBack();
                }
            }
        }
    }

    // 背景を奥にして、手前へ順に描く
    void Draw(Canvas& canvas)
    {
        for (std::size_t index : { 3, 2, 4, 1, 0 })
        {
            const Entity& entity = objects_[index].entity;
            const auto transform = entity.getComponent<TransformComponent>();
            const auto render = entity.getComponent<RenderComponent>();
            if (transform && render)
            {
                render->draw(canvas, transform->x, transform->y);
            }
        }
    }

private:
    // 進めなかったらfalseを返す。Transformがなければ、動かす位置がないので何もしない。
    bool Move(GameObject& object, Vector2 movement)
    {
        const auto transform = object.entity.getComponent<TransformComponent>();
        if (!transform)
        {
            return true;
        }

        const float x = transform->x + movement.x;
        const float y = transform->y + movement.y;
        if (std::clamp(x, object.size.x * 0.5f, kStageWidth - object.size.x * 0.5f) != x
            || std::clamp(y, object.size.y * 0.5f, kStageHeight - object.size.y * 0.5f) != y)
        {
            return false;
        }

        if (const auto collider = object.entity.getComponent<ColliderComponent>())
        {
            for (const GameObject& other : objects_)
            {
                const auto otherTransform = other.entity.getComponent<TransformComponent>();
                const auto otherCollider = other.entity.getComponent<ColliderComponent>();
                if (&other == &object || !otherTransform || !otherCollider)
                {
                    continue;
                }

                // 重なったままColliderを付けても抜け出せるように、新しく重なるときだけ止める
                const auto isOverlapping = [&](float testX, float testY)
                {
                    return std::abs(testX - otherTransform->x) < (collider->width + otherCollider->width) * 0.5f
                        && std::abs(testY - otherTransform->y) < (collider->height + otherCollider->height) * 0.5f;
                };
                if (isOverlapping(x, y) && !isOverlapping(transform->x, transform->y))
                {
                    constexpr float kHitTime = 0.2f;
                    collider->hitTime = kHitTime;
                    otherCollider->hitTime = kHitTime;
                    return false;
                }
            }
        }

        transform->translate(movement.x, movement.y);
        return true;
    }

    std::array<GameObject, kObjectCount> objects_ = { {
        { L"プレイヤー", L"player", { 90.0f, 220.0f }, Shape::Ship, Rgb(84, 184, 255), { 44.0f, 44.0f }, {} },
        { L"敵", L"enemy", { 400.0f, 70.0f }, Shape::Monster, Rgb(255, 122, 107), { 44.0f, 44.0f }, {} },
        { L"壁", L"wall", { 250.0f, 220.0f }, Shape::Wall, Rgb(140, 148, 170), { 44.0f, 160.0f }, {} },
        { L"背景", L"background", { 410.0f, 250.0f }, Shape::House, Rgb(104, 128, 164), { 112.0f, 100.0f }, {} },
        { L"空のEntity", L"empty", { 110.0f, 400.0f }, Shape::Diamond, Rgb(122, 222, 130), { 44.0f, 44.0f }, {} },
    } };
};
