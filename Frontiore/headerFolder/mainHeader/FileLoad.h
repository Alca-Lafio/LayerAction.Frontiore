#pragma once

#include <vector>
#include <string>

#include "../System/constantFile.h"

#include "GimmickData.h" //StageGimmickDataを使うために必要
#include "EnemyPlacementData.h" //【AL-2 敵基盤3b】StageEnemyDataを使うために必要
#include "PaletteAssetTable.h" //PaletteAssetTable・PaletteAssetFileRecord（第11週-M5）を使うために必要
#include "StageSettings.h" //【第15週-M0】StageSettings（クリア条件の種類・スタート・ゴール）を使うために必要

//========================================================================
//第11週-M5（M5-3）：セーブ・ロードの中身をまとめた構造体
//========================================================================
//セーブ・ロードの関数が「引数を7つも8つも受け取る」形だと、項目を1つ足すたびに全呼び出し元を直す必要があるため、
//1つの構造体にまとめた。ロードでは「一時的な入れ物」として使い、成功したときだけ呼び出し元のデータと入れ替える
//（失敗しても呼び出し元のデータには一切触れない。不14・不15・不29）
struct StageFileContent {

	//マスの配列（枠番号。ロードではEDITOR_VECTOR_MAXSIZEの大きさで組み立てる）
	std::vector<int> blockData;

	//ギミックの一覧
	std::vector<StageGimmickData> gimmickData;

	//【AL-2 敵基盤3b】敵の配置の一覧（v5から。v4以前のファイルは0件）
	std::vector<StageEnemyData> enemyData;

	//対応表（枠→画像）
	PaletteAssetTable paletteTable;

	//エディタの幅・高さ（マス数）と背景のプリセット
	int editorWidth = 0;
	int editorHeight = 0;
	int editorBGPresetID = 0;

	//【第15週-M0】ステージ設定（クリア条件の種類・スタート・ゴール。v6から）
	//★既定値は「新しいステージ」の値（ゴール到達）★。v5以下のファイルは LoadStageData() が「敵全滅・マーカー無し」にする
	StageSettings stageSettings;

	//【第15週-M0】読み込み時の確認（ValidateStageSettings()）で読み捨てたマーカーの理由（ロードの時だけ入る。保存では使わない）
	//呼び出し元（エディタ・テストプレイ）がトーストに使う。本番プレイではログだけ
	std::vector<std::string> stageSettingsWarnings;
};

//ステージデータをバイナリファイルへ保存する（第11週-M5：構造体化・v4・一時ファイル経由）
//書く順番：ヘッダ → マス → ギミック → 対応表の記録（使用数1以上の枠だけ）→ 敵の記録（【AL-2 敵基盤3b】v5）
//　→ ステージ設定の記録（【第15週-M0】v6。常に1件）
//一時ファイル（保存先＋".tmp"）に全部書き、閉じて成功を確かめ、renameで入れ替える（共通事項8）。
//途中で失敗したら一時ファイルを消してfalseを返す。元のファイルには触れない。
//成功のトーストは呼び出し元が、trueのときだけ出す
bool SaveStageData(const StageFileContent& content, const std::string& savePath = SAVE_PATH);

//ステージデータをバイナリファイルから復元する（第11週-M5：構造体化・M5-7の手順）
//outContent：出力先の一時的な入れ物。最初に空にしてから組み立てる。
//　　　　　　失敗したら途中の状態のまま返るので、呼び出し元は「成功したときだけ入れ替える」こと
//戻り値：成功したらtrue
//★M5-7の手順（ヘッダ→件数の検査→読み込み→layerIDの変換→印の付け直し→掃除→対応表の組み立て）は、
//　この関数の中だけに書く。エディタとStageDataで手順が食い違わないようにするため（新4）★
bool LoadStageData(StageFileContent& outContent, const std::string& savePath = SAVE_PATH);
