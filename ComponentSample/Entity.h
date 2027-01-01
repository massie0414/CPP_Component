#pragma once

#include <memory>
#include <typeindex>
#include <unordered_map>
#include <utility>

// すべてのコンポーネントの基底クラス
struct Component
{
    virtual ~Component() = default;
};

// コンポーネントを型ごとに1つずつ所有する。位置や描画の処理は持たない。
class Entity
{
public:
    // T型のコンポーネントを作って登録する。同じ型がすでにあれば置き換える。
    template<typename T, typename... Args>
    std::shared_ptr<T> addComponent(Args&&... args)
    {
        auto comp = std::make_shared<T>(std::forward<Args>(args)...);
        components[typeid(T)] = comp;
        return comp;
    }

    // 持っていなければnullptrを返す
    template<typename T>
    std::shared_ptr<T> getComponent() const
    {
        auto it = components.find(typeid(T));
        if (it == components.end())
        {
            return nullptr;
        }
        return std::static_pointer_cast<T>(it->second);
    }

    template<typename T>
    void removeComponent()
    {
        components.erase(typeid(T));
    }

private:
    std::unordered_map<std::type_index, std::shared_ptr<Component>> components;
};
