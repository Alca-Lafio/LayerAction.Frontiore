# LayerAction.Frontiore

**うちの子たちは、話しながら戦う。**
C++20 と DirectX11 で一から作っている、2.5D レイヤーアクションです（ゲームエンジン不使用）。

> 大好きなキャラたちの"らしさ"は、繰り出す一撃ごとに滲み出る。
> 手前・中層・奥を吹っ飛ばしと追撃で駆け巡る、キャラクター熱量優先のハイスピードアクション。

<!-- スクリーンショットをここに入れる（例：docs/images/title.png） -->

| | |
|---|---|
| 🎬 紹介動画 | https://youtu.be/MtsawJO-8BM |
| 🌐 作品紹介サイト | （Google Sites の URL を公開後に記入） |
| 🎮 すぐ遊ぶ | [Releases](../../releases) からビルド済みの zip をダウンロード（同梱の `readme.txt` の利用規約をお読みください） |

---

## 作品の概要

| 項目 | 内容 |
|---|---|
| ジャンル | 2.5D レイヤーアクション（ストーリーモード） |
| 作者 | Alca-Lafio |
| 制作人数 | 1人（企画・プログラム・キャラクター・ドット絵・シナリオ） |
| 制作期間 | 2026年7月〜 |
| 対象 | Windows 10 / 11（64bit） |
| 画面・入力 | 1600×900 ／ キーボード・XInput 対応のゲームパッド（エディタはマウス併用） |

自作の小説で育ててきたオリジナルキャラのグループ「Frontiore」26人が登場します。
戦っている最中にも家族が声をかけ合い、物語で合流するたびに一緒に戦える子が増えていきます。

### ゲームの芯と4本の柱

**芯：そのキャラらしさは、絵にも動きにも宿る。絵で表せない部分を、動きで語るのがこのゲームのコードだ。**

| 柱 | 内容 | 主なコード |
|---|---|---|
| ① キャラクターの個性差別化 | 判定タイプ（単発・範囲・多段・弾・空から落とす）もパラメータも、"らしさ"を出すための手段。同じボタンでも、子によって判定の形が変わる | `ComboData.cpp` `PlayerActor.cpp` `CharacterPlayableData.cpp` `HitboxCollision.cpp` |
| ② レイヤー移動の意味の一貫性 | 手前・中層・奥への移動は、いつも攻めか守りの答えになる。敵を隣のレイヤーへ吹っ飛ばし、チェイスで追う | `LayerTransition.cpp` `TerrainCollider.cpp` |
| ③ エディタとアクションの直結 | エディタに「見た目だけの物」を置かない。置いた壁は、そのまま壁ドンの壁になる（エディタ表示・ゲーム内描画・当たり判定が同じ関数を使う） | `BlockShape.cpp` `sceneEditor.cpp` `StageTalkMarker.cpp` |
| ④ 拡張性優先 | 足しても、今あるものを壊さない。会話を進める部分は画面を触らないので、同じ会話を3つの場面で使い回せる | `textUtility/Scenario/` `TalkController.cpp` `TalkHud.cpp` |

---

## 操作方法

### ステージ

| 操作 | キーボード | ゲームパッド |
|---|---|---|
| 左右移動 | ←→ ／ A・D | 左スティック・十字キー |
| ジャンプ | Space | A ボタン |
| depth を奥へ／手前へ | ↑↓ ／ W・S | 左スティック・十字キー |
| 通常攻撃 | Z ／ 左クリック | X ボタン |
| スマッシュ（敵が飛んでいる間はチェイス） | X | Y ボタン |
| スライド（隣のレイヤーへ） | C ＋ ↑↓ | B ボタン ＋ ↑↓ |
| 必殺技（ゲージ満タンの時） | V | RB ボタン |
| 操作説明の表示切替 ／ 詳細ガイド | F1 ／ F2 | |
| タイトルへ戻る ／ アプリの終了 | T ／ Esc | |

### 会話

| 操作 | キー |
|---|---|
| 送る | クリック ／ Space |
| オート | A |
| 既読スキップ | Ctrl |
| 履歴 | L |

---

## 開発環境

- Visual Studio 2022（プラットフォームツールセット v143）
- C++20（`/std:c++20`）
- DirectX11（Windows SDK。シェーダーは HLSL で自作）
- 構成：**x64 / Debug** と **x64 / Release** で動作を確認しています
  - Release はランタイムライブラリを **/MT（静的）** にしています。Visual C++ 再頒布パッケージが入っていない PC でも動かすためです

DirectX11 の部分は Windows SDK の機能を直接使っています（描画 `d3d11`、数学 `DirectXMath`、音 `XAudio2`・Media Foundation、パッド `XInput`、文字 `Direct2D`・`DirectWrite`）。DirectX Tool Kit などの便利ライブラリは使っていません。

---

## ビルド方法

### 1. 外部ライブラリを用意する

外部ライブラリは容量の都合でリポジトリに含めていません。下の版を取得して、`Frontiore.sln` と同じ階層に `External` フォルダを作って置いてください。
この形で置けば、プロジェクトの設定を変えずにビルドできます（`.vcxproj` が `$(SolutionDir)External\` を見ています）。

| ライブラリ | 動作を確認した版 | 用途 | ライセンス |
|---|---|---|---|
| [DirectXTex](https://github.com/microsoft/DirectXTex) | `may2026`（2026年5月7日） | 画像の読み込み | MIT |
| [glaze](https://github.com/stephenberry/glaze) | `v2.8.4` | JSON・バイナリの読み書き | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | `v1.92.8` | 開発用ツールの画面 | MIT |
| [nlohmann/json](https://github.com/nlohmann/json) | `v3.11.3` | JSON の読み書き | MIT |

```
（リポジトリのルート）
├─ Frontiore.sln
├─ Frontiore/
└─ External/
    ├─ include/
    │   ├─ DirectXTex/  DirectXTex.h, DirectXTex.inl   … DirectXTex の DirectXTex フォルダから
    │   ├─ glaze/       （glaze の include/glaze をフォルダごと）
    │   ├─ imgui/       imgui.h, imgui.cpp, imgui_draw.cpp, imgui_tables.cpp, imgui_widgets.cpp,
    │   │               imgui_internal.h, imconfig.h, imstb_rectpack.h, imstb_textedit.h,
    │   │               imstb_truetype.h, LICENSE.txt
    │   │               ＋ backends/ の imgui_impl_dx11.h/.cpp, imgui_impl_win32.h/.cpp
    │   └─ nlohmann/    json.hpp, LICENSE.MIT
    └─ lib/
        ├─ Debug/    DirectXTex.lib   … ランタイムライブラリ /MDd（既定のまま）
        └─ Release/  DirectXTex.lib   … ランタイムライブラリ /MT
```

### 2. DirectXTex の lib をビルドする

DirectXTex はビルド済みの lib が配布されていないので、ソースからビルドします。

1. DirectXTex `may2026` のソースの zip を取得して展開します
2. `DirectXTex/DirectXTex_Desktop_2022.vcxproj` を Visual Studio 2022 で開きます
3. **x64 / Debug** でビルドします（設定は既定のまま）
4. **x64 / Release** は、プロジェクトのプロパティの「C/C++ → コード生成 → ランタイム ライブラリ」を **マルチスレッド (/MT)** に変えてからビルドします
   - Frontiore の Release は /MT なので、ここが /MD のままだとリンクエラー（LNK2038）になります
5. できた `DirectXTex.lib`（`Bin\Desktop_2022\x64\<構成>\`）を、`External/lib/Debug/` と `External/lib/Release/` に置きます

### 3. Frontiore をビルドする

`Frontiore.sln` を開き、構成を **x64** にしてビルドします。

### うまくいかないとき

- **Windows SDK のバージョンが見つからない：** [プロジェクトのプロパティ] → [構成プロパティ] → [全般] → [Windows SDK バージョン] を、お使いの PC に入っているものに切り替えてください
- **警告 `STL4038`（`<expected>` は C++23 から）：** glaze が出す既存の警告で、動作に影響はありません
- **警告 `LNK4099`（DirectXTex.pdb が見つからない）：** DirectXTex の lib と一緒に pdb を置いていない時に出ます。動作に影響はありません

---

## 素材について（ソースからビルドして遊ぶ場合）

第三者の素材の一部は、利用規約によりこのリポジトリに含めていません。

- **背景の画像**（`Frontiore/asset/image/background/` の jpg 5枚）：そのまま起動すると、背景を読み込めず「load error」のダイアログが出ます。遊ぶ時は、[Releases](../../releases) の zip に入っている `asset/image/background/` の画像を、同じ場所にコピーしてください
- **BGM**：今回の公開版では流しません（起動時のコンソールに `[SoundBank] file not found` が1行出ますが、動作に影響はありません）

ゲームは起動時にコンソールの窓も開きます（開発用のログ表示です）。

---

## クレジット・ライセンス

### このリポジトリの著作権

このリポジトリには、オープンソースのライセンスを付けていません。
プログラム・キャラクター・ドット絵・立ち絵・シナリオ・アイコンの著作権は、作者に帰属します。
閲覧は自由ですが、無断での転載・再配布・改変はご遠慮ください。

（下の「素材」「ライブラリ」は、それぞれの提供元のライセンスに従います）

### 素材

| 素材 | 提供元 | 備考 |
|---|---|---|
| フォント「PixelMplus」 | itouhiro 様（M+ bitmap fonts をもとに作成） | M+ FONT LICENSE。ライセンス文は `Frontiore/asset/font/mplus_bitmap_fonts/` |
| 背景イラスト | [ゲームまてりあるず](https://game-materials.com/) 様 | リポジトリには含めず、Releases の zip にのみ同梱 |

キャラクター・ドット絵・立ち絵・アイコンは自作です。

### ライブラリ

上の「ビルド方法」の表のとおり、いずれも MIT ライセンスです。

---

## 開発について

- このリポジトリは公開用に作り直したもので、1コミットから始めています。開発中の作業ファイルや第三者の素材を、履歴に残さないためです
- 開発では、実装の前に「何を作るか（仕様書）」と「なぜそうしたか（設計判断の記録）」を分けて書き、比べた案と困る点まで残しています（記録そのものは、このリポジトリには含めていません）
