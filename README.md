# コンポーネント設計のサンプル

![コンポーネント設計](docs/component-eyecatch.png)

ゲームオブジェクトに部品（コンポーネント）を付け外しすると何が変わるかを、画面で確認できるC++のサンプルプログラムです。`addComponent` 関数が1行ずつ何をしているかも、実際の型やアドレスと一緒に表示します。

解説記事: [C++で学ぶコンポーネント設計とaddComponent関数の仕組み](https://massie0414.com/index.php/programming/cpp/17193/)

![壁からColliderを外して、すり抜けている画面](docs/screenshot-wall.png)

実行中の動画: [docs/component-sample-demo.mp4](docs/component-sample-demo.mp4)（約40秒、音声なし）

## 必要な環境

- Windows 10 / 11 (x64)
- Visual Studio 2026（「C++ によるデスクトップ開発」ワークロード、ツールセット v145）

描画にはWindows標準のWin32 APIとDirect2Dを使っているため、外部ライブラリは不要です。

## 実行方法

1. `ComponentSample.sln` をVisual Studio 2026で開く
2. F5キーで実行する

## 操作

| 操作 | 動作 |
|---|---|
| Tab | Entityを選ぶ |
| 1～5 | 選んだEntityのコンポーネントを付ける / 外す |
| C | 選んだEntityに、別の色のRenderをもう一度追加 |
| 矢印キー | Inputを持つEntityの移動 |
| R | 最初から |
| Esc | 終了 |

## 画面の見方

- 左側はステージです。緑の枠はColliderの範囲で、ぶつかると赤くなります。
- 右上の表は、Entityが持っているコンポーネントです。マスの文字は、コンポーネントのアドレスの下4桁です。
- 右下は、最後に呼んだ `addComponent` の実行内容です。

## コンポーネントの組み合わせ

「プレイヤー」や「壁」というクラスはありません。違いは、次の組み合わせだけです。

| Entity | Transform（位置） | Render（描画） | Collider（当たり判定） | Input（矢印キーで移動） | Patrol（左右に往復） |
|---|---|---|---|---|---|
| プレイヤー | ○ | ○ | ○ | ○ | |
| 敵 | ○ | ○ | ○ | | ○ |
| 壁 | ○ | ○ | ○ | | |
| 背景 | ○ | ○ | | | |
| 空のEntity | | | | | |

## 試してみること

### 壁をすり抜ける

Tabキーで壁を選び、3キーでColliderを外すと、プレイヤーが壁をすり抜けます。もう一度3キーを押すと、またぶつかるようになります。

### 壁を動かす

壁を選んで5キーでPatrolを付けると、壁が左右に往復します。壁専用の移動処理は書いていません。

### 空のEntityを組み立てる

空のEntityを選んで2キーでRenderを付けても、まだ何も表示されません。描く位置を持つTransformがないためです。1キーでTransformを付けると表示されます。このように、コンポーネント同士には依存関係があります。

![Transformがないので表示されない画面](docs/screenshot-dependency.png)

続けて4キーでInputを付けると、プレイヤーと同時に矢印キーで動きます。

### 同じ型をもう一度追加する

Cキーを押すと、別の色のRenderをもう一度追加します。コンポーネントは型ごとに1つなので、前のRenderと置き換わり、アドレスが変わります。

![Renderが置き換わった画面](docs/screenshot-replace.png)

## addComponentの実装

`Entity.h` の `addComponent` は、解説記事と同じ処理です。

```cpp
template<typename T, typename... Args>
std::shared_ptr<T> addComponent(Args&&... args)
{
    auto comp = std::make_shared<T>(std::forward<Args>(args)...);
    components[typeid(T)] = comp;
    return comp;
}
```

記事のコードとの違いは次のとおりです。

- コンポーネントを外すための `removeComponent` を追加しています。
- 2Dのサンプルなので、`TransformComponent` はxとyだけを持ち、初期位置をコンストラクタで受け取ります。
- `RenderComponent` はメッシュ名の代わりに、図形の種類と色を受け取ります。

画面の `use_count` は、`addComponent` から戻った直後の値です。Entityの中のマップと、戻り値を受け取った変数の両方が同じコンポーネントを持つため、2になります。

## ファイル構成

| ファイル | 内容 |
|---|---|
| `ComponentSample.sln` | ソリューション |
| `ComponentSample/Entity.h` | `Component` と `Entity`（`addComponent` / `getComponent` / `removeComponent`） |
| `ComponentSample/Components.h` | 位置、描画、当たり判定、入力、往復のコンポーネント |
| `ComponentSample/Game.h` | Entityの作成と更新 |
| `ComponentSample/main.cpp` | ウィンドウ、操作、画面の描画 |
| `ComponentSample/Canvas.h` | Direct2Dを使う描画の補助 |
| `docs/` | スクリーンショット、実行中の動画、アイキャッチ画像 |
