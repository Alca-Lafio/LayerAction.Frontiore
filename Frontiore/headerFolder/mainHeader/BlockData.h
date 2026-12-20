#pragma once

#include <vector>
#include <cstdint>
#include <ctime>
#include <cstddef> //offsetof（構造体の先頭から各メンバまでのバイト数を求めるマクロ）を使うために必要（第11週-M5）

#include "../System/constantFile.h"
#include "../System/BackGoundPreset.h"

//レイヤーのID
//★この並びは「空間順（手前 → 奥）」であり、配列順と兼用している★
//第13週-M2にて、従来の Default / Front / Back の順から並べ替えた。
//
//理由：従来の並びは配列のインデックス用であり、空間的な順序になっていなかった。
//　　　get_vectorIndex() は「配列の何番目の部屋か」を求める関数なので、
//　　　空間順である必要がまったく無かったため。
//　　　しかしZ座標を計算するには空間順が必須であり、
//　　　従来の並びのまま計算すると「中層 → 手前 → 奥」というありえない配置になる。
//
//★Layer_Default は 0 ではないので、ゼロ初期化に頼らないこと★
//　LayerID型のメンバは必ず「= LayerID::Layer_Default」と明示的に初期化すること。
//　ゼロ初期化すると Layer_Front になってしまう。
//並べ替えにより、LayerID と DepthID の両方が
//「インデックスが増える＝奥へ」で統一されている
enum LayerID {
	Layer_Front,   //手前画面
	Layer_Default, //通常の真ん中にあるレイヤー
	Layer_Back,    //奥画面

	LastLayer,
};

enum DepthID {
	Depth_Near, //手前にある方
	Depth_MidNear,
	Depth_Middle, //中間、基準
	Depth_MidFar,
	Depth_Far, //奥にある方

	LastDepth,
};

//配列の最大要素数
//要素数に関してレイヤー数＊ミニレイヤー数＊ｘ最大値＊ｙ最大値
//ここのsize_tの理由は「std::vector の部屋番号の型がそもそも size_t だから」なのと、
// 「負数が無い（確実に０以上）」のと「オーバーフローしにくい（約1840京）」の三つの理由から
constexpr size_t EDITOR_VECTOR_MAXSIZE = LayerID::LastLayer * DepthID::LastDepth * STAGE_X_MAX * STAGE_Y_MAX;

//配列の位置を算出してくれる
size_t get_vectorIndex(LayerID ID_layer, DepthID ID_deepth, int x, int y);

//【第13週-M2】セーブデータv2以前のlayerIDを、v3（並べ替え後）のlayerIDへ変換する
//旧並び：Layer_Default=0 / Layer_Front=1 / Layer_Back=2
//新並び：Layer_Front=0   / Layer_Default=1 / Layer_Back=2
//ロード処理から呼ぶ。範囲外の値が来た場合はLayer_Defaultを返す（安全側に倒す）
int ConvertOldLayerIDToNew(int oldLayerID);

//【第13週-M2】レイヤーとミニレイヤーから、3D空間のZ座標を求める
//
//全レイヤー・全depthを「手前から奥へ通し番号を振った15スロットの1本の定規」として扱う。
//
//  手前                                                    奥
//  ┌──────────────┬──────────────┬──────────────┐
//  │  Layer_Front   │ Layer_Default  │  Layer_Back    │
//  │  0  1  2  3  4 │  5  6  7  8  9 │ 10 11 12 13 14 │
//  └──────────────┴──────────────┴──────────────┘
//
//グローバルスロット番号 ＝ layerID × LastDepth + depthID
//Z座標 ＝ グローバルスロット番号 × GRID_CELL_SIZE
//
//★enumを空間順に並べ替えたため、変換関数を挟まず直接計算できる★
//★1スロットの幅は GRID_CELL_SIZE で固定すること★
//　見た目の奥行き感は「Zの間隔」「カメラ距離」「画角」の3つで決まり、
//　この3つは効果が打ち消し合う。Zの間隔を見た目都合で動かすと、
//　企画書の「各レイヤーの奥行きの幅は5ブロック分」と噛み合わなくなり、
//　depth差1が「1ブロック分の距離」でなくなって判定設計の根拠も消える。
//　調整はカメラ側（画角・距離）だけで行うこと。
//
//★戻り値をキャッシュしないこと★
//　EnemyActor と Projectile は実行中にレイヤーが変化しうる
//　（第10週-Act1のレイヤー・スマッシュで実装予定）。
//　生成時に計算して保持すると、吹き飛ばして奥へ飛ばしたのに
//　見た目が手前のレイヤーに残ることになる。
//　ただし地形描画ループ内では、レイヤー・depthのループ直後に1回だけ算出し、
//　内側のループでは変数を使い回すこと（マスごとに呼ばない）
float SlotToWorldZ(LayerID layerID, DepthID depthID);

//【AL-4 巻き込み】描画Z（ピクセル。SlotToWorldZ() と同じ単位）に一番近いスロット（レイヤー・depth）を求める
//全スロット（3レイヤー×5depth）の SlotToWorldZ() との差の絶対値が最小のものを返す（同じ差なら手前側）
//★逆算の式を使わない★（SlotToWorldZ() の中身に依存しないので、スロットの並べ方を変えてもこの関数は直さずに済む）
void FindNearestSlotForWorldZ(float worldZ, LayerID& outLayer, DepthID& outDepth);

//【depth の凍結】その depth を今使うか（凍結中は Depth_Middle だけ true、凍結していなければ全部 true）
//★スイッチ DEPTH_FROZEN_TO_MIDDLE を見るのは、この関数だけ★
//当たり（CanInteractInDepth 等）・描き方（DecideLayerDrawStyle）・地形の一覧・ステージの読み込み・エディタは、全部この関数に聞く
bool IsDepthActive(DepthID depthID);

//【depth の凍結】使う depth に寄せる（凍結中は Depth_Middle、凍結していなければそのまま）
//スタート・ゴール・会話の印・弾など、「置いてある depth で使いたいが、凍結中は Middle で使う」物に使う
DepthID ActiveDepthOf(DepthID depthID);

//【第13週-M2】指定したレイヤーを正面から見るためのカメラZを求める
//カメラは常に「アクティブレイヤーの中心スロットから、一定距離だけ手前」に置く。
//これにより、プレイヤーは常にカメラから同じ距離にいることになり、
//レイヤーを移動しても絵が縮まない。
//　カメラZ ＝ そのレイヤーの中心スロットのZ − カメラ距離
//奥＝+Z なので、カメラは対象より手前（Zが小さい側）に置く必要がある。
//そのため戻り値は負の値になることがある
float CalcCameraZForLayer(LayerID layerID);

//セーブデータの現行バージョン
constexpr int Now_SaveDataVersion = 7;
/*　☆更新履歴
第9週-M4：ギミックセクション追加に伴い1→2へ
第13週-M2：LayerID enumの並べ替え（Default/Front/Back → Front/Default/Back）に伴い2→3へ
　　　　　　セーブデータは配列を丸ごとバイナリで書き出す形式であり、
　　　　　　配列インデックスがenum順に依存しているため、
　　　　　　並べ替えると既存データのブロックが別のレイヤーへ移動してしまう。
　　　　　　ロード時にv3未満のlayerIDを変換することで後方互換を保つ。
第11週-M5：対応表（枠→画像。PaletteAssetFileRecord）のセクション追加に伴い3→4へ
　　　　　　ヘッダの末尾に paletteAssetElementCount を足し、ギミックの記録の後ろに対応表の記録を並べる。
　　　　　　v4未満のファイルは、マスで使われている枠をすべて内蔵として組み立てる（後方互換）。
AL-2 敵基盤3b：敵の記録の追加に伴い4→5へ
　　　　　　ヘッダの末尾（paletteAssetElementCountの直後）に enemyElementCount を足し、対応表の記録の後ろに敵の記録（StageEnemyData）を並べる。
　　　　　　v5未満のファイルは敵0件として読む（後方互換）。マスの並びは変えていない。
第15週-M0：ステージ設定（クリア条件の種類・スタート・ゴール）の記録の追加に伴い5→6へ
　　　　　　ヘッダの末尾（enemyElementCountの直後）に stageSettingsElementCount（0か1）を足し、敵の記録の後ろにステージ設定の記録（StageSettingsFileRecord）を1件並べる。
　　　　　　v6未満のファイルは「クリア条件＝敵全滅・スタート／ゴール＝無し」として読む（後方互換。今までの遊び方を変えない）。マスの並びは変えていない。
第21週-M6：会話の印（StageTalkMarkerFileRecord）の記録の追加に伴い6→7へ
　　　　　　ヘッダの末尾（stageSettingsElementCountの直後）に talkMarkerElementCount を足し、ステージ設定の記録の後ろに会話の印の記録を件数分並べる。
　　　　　　v7未満のファイルは会話の印0件として読む（後方互換）。マスの並びは変えていない。

　☆各バージョンの増分の一覧
　v1：ヘッダ（gimmickElementCountの手前まで）＋マス
　v2：＋ヘッダに gimmickElementCount ＋ギミックの記録
　v3：（ファイルの形は同じ）LayerIDの並びの意味が変わった
　v4：＋ヘッダに paletteAssetElementCount ＋対応表の記録
　v5：＋ヘッダに enemyElementCount ＋敵の記録
　v6：＋ヘッダに stageSettingsElementCount ＋ステージ設定の記録
　v7：＋ヘッダに talkMarkerElementCount ＋会話の印の記録
　ファイルの並び：ヘッダ → マス → ギミック → 対応表の記録 → 敵の記録 → ステージ設定の記録 → 会話の印の記録
*/

//SaveDataの冒頭に付ける必要のあるデータ
//バージョン違いとかを観測し、方法を変える必要などがあるために、必要である
struct StageSaveHeader {
	uint32_t magicNumber = STAGE_SAVE_MAGIC_NUMBER; //「このファイルはこのゲームのステージデータだ」と分かる固定値
	int SaveDataVersion = Now_SaveDataVersion; //あくまでもセーブデータのバージョン
	size_t dataElementCount = 0; //保存時に vecBD_BlockDataList.size() を代入する。データのサイズ
	time_t SaveDataTime = 0; //保存時に time(nullptr) を代入する。保存時の時間
	char stageName[128] = {};
	int save_STAGEX_MAX = STAGE_X_MAX; //保存時のX軸配列サイズ（座標変換ロード用）
	int save_STAGEY_MAX = STAGE_Y_MAX; //保存時のY軸配列サイズ（同上、下端基準変換にも使用）
	int save_LayerCount = static_cast<int>(LayerID::LastLayer); //保存時のレイヤー数（今回は整合性チェック用途のみ。座標変換自体には使わない）
	int save_DepthCount = static_cast<int>(DepthID::LastDepth); //保存時のdepth数（oldIndex逆算の割り算に必須）
	int save_EditorWidth = 0; //保存時のステージサイズ（横）
	int save_EditorHeight = 0; //保存時のステージサイズ（縦）
	int save_EditorPreset = static_cast<int>(BackgroundPresetID::BG_NONE); //背景プリセット

	//第9週-M4：末尾に追加。v1ファイルとのバイナリ互換性を保つため、必ずこの位置に置くこと
//（途中に挿し込むと、v1ファイル読み込み時にこれ以降の全フィールドがズレて読まれる）
	size_t gimmickElementCount = 0; //第9週-M4：保存するギミック件数

	//第11週-M5（M5-4）：gimmickElementCountの直後に追加。同じ理由で必ずこの位置に置くこと
	//（v1～v3のファイルは、ここより前までしかヘッダを持っていない。読み込みは版を見て必要な分だけ読む）
	size_t paletteAssetElementCount = 0; //第11週-M5：保存する対応表（枠→画像）の記録の件数

	//【AL-2 敵基盤3b】paletteAssetElementCountの直後に追加。同じ理由で必ずこの位置に置くこと
	//（v1～v4のファイルは、ここより前までしかヘッダを持っていない。読み込みは版を見て必要な分だけ読む）
	size_t enemyElementCount = 0; //AL-2 敵基盤3b：保存する敵の記録の件数

	//【第15週-M0】enemyElementCountの直後に追加。同じ理由で必ずこの位置に置くこと
	//（v1～v5のファイルは、ここより前までしかヘッダを持っていない。読み込みは版を見て必要な分だけ読む）
	size_t stageSettingsElementCount = 0; //第15週-M0：保存するステージ設定の記録の件数（0か1）

	//【第21週-M6】stageSettingsElementCountの直後に追加。同じ理由で必ずこの位置に置くこと
	//（v1～v6のファイルは、ここより前までしかヘッダを持っていない。読み込みは版を見て必要な分だけ読む）
	size_t talkMarkerElementCount = 0; //第21週-M6：保存する会話の印の記録の件数
};

//第11週-M5（M5-4）：v1のヘッダの大きさ＝gimmickElementCountの直前まで
//★ sizeof(StageSaveHeader) - sizeof(gimmickElementCount) で求めてはいけない（⑥）★
//　項目を足した瞬間に値がズレて、v1～v3が読めなくなる。offsetofなら「その項目の手前まで」を直接表す
constexpr size_t STAGE_SAVE_HEADER_V1_SIZE = offsetof(StageSaveHeader, gimmickElementCount);

//第11週-M5（M5-4）：paletteAssetElementCountがgimmickElementCountの「直後」にあることをコンパイル時に確かめる
//C++20の補足：static_assertは「コンパイルするときに条件を確かめ、外れていればビルドを止める」もの。
//実行時のコストはゼロで、うっかり間に項目を挿し込んだときにその場で気づける
static_assert(offsetof(StageSaveHeader, paletteAssetElementCount) == offsetof(StageSaveHeader, gimmickElementCount) + sizeof(size_t),
	"StageSaveHeader：paletteAssetElementCountはgimmickElementCountの直後に置くこと（間に項目を挿すとv1～v3が読めなくなる）");

//【AL-2 敵基盤3b】enemyElementCountがpaletteAssetElementCountの「直後」にあることをコンパイル時に確かめる（上と同じ書き方）
static_assert(offsetof(StageSaveHeader, enemyElementCount) == offsetof(StageSaveHeader, paletteAssetElementCount) + sizeof(size_t),
	"StageSaveHeader：enemyElementCountはpaletteAssetElementCountの直後に置くこと（間に項目を挿すとv1～v4が読めなくなる）");

//【第15週-M0】stageSettingsElementCountがenemyElementCountの「直後」にあることをコンパイル時に確かめる（上と同じ書き方）
static_assert(offsetof(StageSaveHeader, stageSettingsElementCount) == offsetof(StageSaveHeader, enemyElementCount) + sizeof(size_t),
	"StageSaveHeader：stageSettingsElementCountはenemyElementCountの直後に置くこと（間に項目を挿すとv1～v5が読めなくなる）");

//【第21週-M6】talkMarkerElementCountがstageSettingsElementCountの「直後」にあることをコンパイル時に確かめる（上と同じ書き方）
static_assert(offsetof(StageSaveHeader, talkMarkerElementCount) == offsetof(StageSaveHeader, stageSettingsElementCount) + sizeof(size_t),
	"StageSaveHeader：talkMarkerElementCountはstageSettingsElementCountの直後に置くこと（間に項目を挿すとv1～v6が読めなくなる）");


//【第13週-M3】レイヤーごとの描画方法
enum LayerDrawStyle {
	Style_Normal,      //通常描画＋背面法アウトライン
	Style_OutlineOnly, //12辺ラインのみ（中身を描かない）
	Style_Hidden,      //描画しない
	Style_SeeThrough,  //【第17週-追加】普通に描く＋プレイヤーの周りの穴（穴の中は12辺ライン）。不透明の物だけ（ToOpaqueDrawStyle()が返す）
	//Style_Transparent,  //半透明（将来追加予定）
};

//【第13週-M3】プレイヤーとの位置関係から、描画スタイルを決定する
//
//★判定の基準は「レイヤー」ではなく「グローバルスロット番号」★
//
//当初はレイヤー単位で判定していたが、それだと
//「同じレイヤー内で、プレイヤーより手前のdepthにあるブロック」が
//通常描画されてしまい、プレイヤーを隠してしまう。
//TERRAIN_DEPTH_RANGE = 0（depth完全一致）にした以上、
//そのブロックには乗れないため、視界を塞ぐだけの存在になる。
//
//15スロットを「手前から奥へ通し番号を振った1本の定規」として扱い、
//プレイヤーのスロットより手前なら輪郭線、という単純な大小比較にする。
//これによりレイヤーをまたぐかどうかを気にする必要が無くなる。
//
//activeLayer / activeDepth : プレイヤーが今いるスロット
//targetLayer / targetDepth : 判定対象のブロックのスロット
LayerDrawStyle DecideLayerDrawStyle(
	LayerID activeLayer, DepthID activeDepth,
	LayerID targetLayer, DepthID targetDepth);

//【第17週-追加】DecideLayerDrawStyle() の結果を、不透明の物（地形ブロック・地形として当たるギミック）用に読み替える
//手前（線だけ）かつシースルーが使える時だけ Style_SeeThrough を返し、それ以外はそのまま返す
//★呼ぶのは StageData::BlockDraw() と GimmickDrawOpaque() だけ★
//埋没スキップ（IsBlockFullyBuried()）・半透明の物（GimmickDrawTranslucent()・GoalDraw()）では呼ばない。
//埋没スキップは手前が「線だけ」のまま＝ふたにならない、と判定し続けるので、穴の奥のブロックが黒く抜けない
//style              : DecideLayerDrawStyle() の結果
//isSeeThroughActive : このフレームでシースルーを使うか（StageData がフレームごとに1回決めた値）
LayerDrawStyle ToOpaqueDrawStyle(LayerDrawStyle style, bool isSeeThroughActive);

//【第13週-M3】プレイヤーとの距離から、色の減衰率を求める
//
//★減衰はレイヤー単位のまま★
//depth単位で減衰させると、同じレイヤー内で5段階の明るさが生まれ、
//「レイヤーが変わった」のか「depthが変わった」のかが見分けられなくなる。
//レイヤーの区切りを視覚的に保つため、減衰はレイヤー単位で掛ける
float CalcLayerFadeRate(LayerID activeLayer, LayerID targetLayer);


/*
//別にこれを配列で保存する必要性って無くない？
//テクスチャデータさえあれば充分では？
struct  BlockData
{
	//テクスチャIDってintで足りるんか？
	//符号ありで2,147,483,647、符号無しで4,294,967,295
	//約２１億と約４２億
	//流石にいける、のか？
	int textureID = 0;

	//最大でもshort型 (32767 / 65535) の限界までは行かないだろうけど、
	//型としてはintにしておく
	//というかshortの最大まで行かれると容量的にマズいんだけど
	//なんならuint8_t (256) でも全然足りると思う
	int gridX = 0;
	int gridY = 0;
	LayerID enum_layerID = LayerID::Layer_Default;
	DepthID enum_depthIndex = DepthID::Depth_Middle;
};
//空白を含めた連続性のあるデータにするなら、上の構造体は不要。
//１ステージに使える画像は２５５。１つは空白用なので使えない
//パレットのデータはイコールでいわゆるメタデータでは？
//ステージに配置するデータはその対応するパレットのＩＤ / 配置順
//０が空白用
*/
//todo 現状はとりあえず、テクスチャデータを保存しておく

//配列に関して
/*
	とりあえず、現状そんな広くなくて良いので、
	・３レイヤー、
	・１レイヤー＝５ミニレイヤー、
	・１ミニレイヤー＝最大２５６＊２５６ブロック
	・１ブロック＝６４ピクセル
	で換算している
	なので、要素数的には最大約100万要素。
	ＵＩＮＴ８＿ｔ（１バイト）なら約１ＭＢ、
	ＩＮＴ（４バイト）なら約４ＭＢ


・std::vector（連続）
　「空白」でもそれを示すデータが入っている配列で、つまり空白もすべて確保。
　配列の位置がブロックの位置に等しいので、入れるデータが画像データだけで良くなるので、逆に軽い。
　前回のSLCでも使った、割といつものやつ
　最初から最大サイズ分の部屋を「1列」にすべて確保する（１次元配列）。
　その分、拡張性に関しては苦手だけども


・std::vector(不連続)
　いわゆる「空白」はデータが無い場所であり、ブロックのある場所にしかデータが無い。
　保存しておくデータと、そのデータの本来の場所を纏めた構造体を、ブロックを置くたびに push_back していく方式。
　特定の座標のブロックを探すために、配列を頭から順番に走査して探す必要がある。
　なので、要素数が1000個を超えたあたりからゲームが重くなる、らしい。
　基本的には実戦で使ってはいけないアンチパターンなんだと。

・unordered_map
　ステージの大きさが大きいなら早いし、メモリも使うだけを確保するので軽い。
　けど、恐らく256*256でも大きいっぽい現状では逆に過剰にメモリを食うらしい
　縦横が2000 * 2000、約6,000万要素ぐらいになってからが切り替えの目安
　それかステージの大半がスカスカか。
　それならこれ使う必要性は無いし、2000*2000とか64ピクセルで１ブロックな現状では過剰では？
　それこそ前回のSLCとかなら最大10000000ピクセルだから使えそうだけど、今回は要らない

・チャンク方式
　Gemini君にいろいろと聞いてたら出てきた方式。
　いわゆるマイクラのそれ
　要素数 N の四辺で区切った１チャンクと呼ばれる区切りを１纏まりでvectorにして、
　その纏まり配列の場所をunordered_mapで記録しておくみたいな？
　いわゆる「std::vector（連続）」と「unordered_map」のハイブリッド方式
	以下Geminiより
		例えば $16 \times 16$ マスの小さな「連続vector（チャンク）」を作り、そのチャンク自体を unordered_map で管理する方式。
		プレイヤーの周りにあるチャンクだけをメモリに読み込んで処理するため、
		マインクラフトのように「世界が無限に広いゲーム」を作るときには必須となる技術です。
		ただし、座標の計算（今プレイヤーがいるのはどのチャンクの、どこのマスか？）や、
		チャンクの生成・破棄の管理が必要になり、コードを書く難易度は跳ね上がります。

*/