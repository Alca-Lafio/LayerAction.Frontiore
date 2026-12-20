#pragma once

//このファイルが担当するもの（第11週-M4。共通事項9.2）：
//_DEBUGビルド限定の「わざと失敗させる」スイッチをまとめて置く場所。
//保存の失敗・リネームの失敗といった異常系を、実際に壊れたファイルやディスク容量不足を
//再現しなくても確認できるようにするためのもの。第17週-M2（異常系の総点検）でもそのまま使う。
//
//★Releaseビルドには一切入らない★
//　_DEBUGのときだけスイッチを効かせ、そうでないときは同じ名前をすべてfalseのまま定義することで、
//　呼ぶ側（if文の条件等）は#ifdefを書かずに済む＝Debug/Releaseでコードの形（分岐の有無）を変えずに済む
//
//C++20の補足：inline constexprの変数（C++17から使える機能）は、
//このヘッダーを複数のcppファイルからincludeしても、実体が重複せず1つにまとまる
//（inlineを付けないと、複数のcppでincludeしたときに多重定義エラーになる）

#include <string_view> //【第17週-M2-1】std::string_view（対象のファイル名の定数）を使うために必要

#ifdef _DEBUG

//セーブでヘッダを書いた直後に失敗させる（第11週-M5で使用）
inline constexpr bool FAULT_STAGE_SAVE_AFTER_HEADER = false;

//セーブの入れ替え（rename）を失敗させる（第11週-M5で使用）
inline constexpr bool FAULT_STAGE_SAVE_RENAME = false;

//.metaの保存の入れ替え（rename）を失敗させる（第11週-M4で使用）
inline constexpr bool FAULT_META_SAVE_RENAME = false;

//欠損用の画像の作成を失敗させる（第11週-M5で使用）
inline constexpr bool FAULT_MISSING_TEXTURE_CREATE = false;

//アルファテスト用シェーダーの作成を失敗させる（第11週-M5で使用）
inline constexpr bool FAULT_ALPHA_TEST_SHADER_CREATE = false;

//【第17週-追加】シースルー用のシェーダー3本と定数バッファの作成を失敗させる
//（手前の不透明な物が今まで通り線だけで描かれ、ログが1回出ることを確かめるため）
inline constexpr bool FAULT_SEE_THROUGH_SHADER_CREATE = false;

//【AL-2 敵基盤3b】保存時に、敵の種類番号を知らない値（200）で書く
//（ロードで既定の種類に置き換わり、ログが出ることを確かめるため）
inline constexpr bool FAULT_ENEMY_TYPE_UNKNOWN_ON_SAVE = false;

//【第17週-M2-1】対象の画像の、IDの素の値を使用済みとみなし、#1から試す（衝突回避の確認用）
inline constexpr bool FAULT_FORCE_PATH_HASH_COLLISION = false;

//【第17週-M2-1】対象の画像の、保存済みのIDを、他の画像が先に使った状態にする（④の重複の確認用。1回の起動で1回だけ）
inline constexpr bool FAULT_FORCE_PATH_HASH_DUPLICATE = false;

//【第17週-M2-1】上の2つを効かせる画像のファイル名（フルパスではない）
inline constexpr std::string_view FAULT_PATH_HASH_TARGET_FILE_NAME = "HashTest.png";

#else

//Releaseビルドでは、呼ぶ側が#ifdefを書かずに済むよう、同じ名前をすべてfalseで定義する
inline constexpr bool FAULT_STAGE_SAVE_AFTER_HEADER = false;
inline constexpr bool FAULT_STAGE_SAVE_RENAME = false;
inline constexpr bool FAULT_META_SAVE_RENAME = false;
inline constexpr bool FAULT_MISSING_TEXTURE_CREATE = false;
inline constexpr bool FAULT_ALPHA_TEST_SHADER_CREATE = false;
inline constexpr bool FAULT_SEE_THROUGH_SHADER_CREATE = false;           //【第17週-追加】
inline constexpr bool FAULT_ENEMY_TYPE_UNKNOWN_ON_SAVE = false;
inline constexpr bool FAULT_FORCE_PATH_HASH_COLLISION = false;           //【第17週-M2-1】
inline constexpr bool FAULT_FORCE_PATH_HASH_DUPLICATE = false;           //【第17週-M2-1】
inline constexpr std::string_view FAULT_PATH_HASH_TARGET_FILE_NAME = ""; //【第17週-M2-1】Releaseでは空（どの画像とも一致しない）

#endif //_DEBUG
