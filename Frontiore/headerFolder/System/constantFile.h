#pragma once

#include <cstdint>  //uint32_tを使うために必要（constantFile.h側がこれを前提にしている）

//マクロというか、定数？
//関数に constexpr をつけると、引数がコンパイル時に決まっている場合、関数全体の計算をコンパイル時に行ってくれるんだって
//constとの違いはあくまでもこれは「コンパイル時」の話かどうか
//const = 開けるまで中身は分からないけど、一度決まったら変更できない鍵付きの箱
//constexpr = 出荷される前から中身が完全に決まっている箱
// このファイルでは様々な場所で使う定数を定義しておく

//ウィンドウクラスの名前は要らんでしょ

//ウィンドウアイコンに関しても要らない

//ここは画面の最大値
constexpr int SCREEN_WIDTH = 1600;
constexpr int SCREEN_HEIGHT = 900;

//角度の話
// sincosとかでけっこう使ったり使わなかったりするからね、定義はしておく
//角度は0〜359°
constexpr int MAX_ANGLE = 360;

//Initを換える必要があるものを消すときに、何フレーム分残しておくのかの定義
//これ（FRAME_DELAY）はRootGameDataでしか使われていないので、そちらに映す

//ステージの最大ブロック数、あるいはエリア数？
constexpr int STAGE_X_MAX = 256;
constexpr int STAGE_Y_MAX = 256;

//配列の最大要素数に関してはレイヤー数、ミニレイヤー数の関係でここでは定義できない
//なんならあれ全部定義された定数使った計算式だから変更の必要性無いけども


// 1マスのワールド単位でのサイズ（仮値、後で変更可）
constexpr float GRID_CELL_SIZE = 64.0f;


//日本語のドットフォントのパス
constexpr const char* JP_FONT_PATH = "asset/font/PixelMplus12-Regular.ttf";

// imguiで使う日本語フォントのデフォルトサイズ
constexpr const float JP_FONT_SIZE = 12.0f;

//F2の詳細ガイド（画面全体の暗転ガイド）のフォント拡大率
//画面全体を使うので、通常のUI（JP_FONT_SIZE = 12.0f）より大きくして読みやすくする
constexpr float GUIDE_OVERLAY_FONT_SCALE = 2.0f;

//【会話の文字送り】会話の文字（g_UiSystem）に1回の描画で渡す時間の上限（秒）
//読み込みなどで画面が止まった後に、止まった時間の分だけ文字送りが一気に進まないようにする
//1.0f / 30.0f ＝ 2フレーム分。ふだんの 60fps（約0.0167秒）では届かないので、文字の速さは変わらない
constexpr float UI_TEXT_MAX_DT = 1.0f / 30.0f;

//【ツールの共通の土台】文字の大きさの段階
//PixelMplus12（12px のドットフォント）の1倍・2倍・3倍だけを使う（半端な倍率はドットの太さが不ぞろいになる）
//ツールは NORMAL、見出しは LARGE、細かい補足だけ SMALL
constexpr float UI_FONT_SIZE_SMALL = 12.0f;  //細かい補足（読み込んだ大きさ JP_FONT_SIZE と同じ＝今の見た目のまま）
constexpr float UI_FONT_SIZE_NORMAL = 24.0f; //ツールの文字の基本（2倍）
constexpr float UI_FONT_SIZE_LARGE = 36.0f;  //見出し（3倍）

//【ステージエディタの道具箱】右の列の道具箱の幅（文字 16 個分＝384px）と下端（下は保存・テストプレイのボタン）
//★クリックしても置かれない右の範囲（sceneEditor の UIArea_RightWidth）も、この値で決める★
constexpr int EDITOR_TOOLBOX_WIDTH = static_cast<int>(16.0f * UI_FONT_SIZE_NORMAL);
constexpr int EDITOR_TOOLBOX_BOTTOM = 690;

//パネルのパスだけ山ほど使うから先に設定しておく
constexpr const char* PANEL_PATH = "asset/image/ui/Panel.png";

//地形ブロック表示用デフォルトテクスチャのパス（インゲーム用。エディタ側は従来通りPANEL_PATHのまま）
constexpr const char* TERRAIN_BLOCK_PATH = "asset/image/ui/terrain/terrain_stone_block_center.png";

//地形ブロック上面（疑似3D表現）の歪み量
//-0.5〜0.5のローカル単位に対する「加算量」であり、絶対ピクセル値ではなく比率で持たせている
//（SetSize()でGRID_CELL_SIZE相当の大きさを渡した時点で、自動的にその大きさ分だけ拡大されるため）
constexpr float ISO_TOP_SKEW_X = 0.15f; //奥行き方向の横ズレ量（比率susu）
constexpr float ISO_TOP_SKEW_Y = 0.30f; //奥行き方向の縦ズレ量（比率）

//削除のコード用の画像パス
constexpr const char* CLEAR_PANEL_GUIDE_PATH = "asset/image/ui/text/DeletePanelText.png";

//エッジスクロール（エディタの範囲ドラッグ中、マウスが画面端に寄ったら自動でカメラを動かす機能）用の定数
//帯1段分の幅（ピクセル）。1ブロック分を単位にすることで、グリッド基準のエディタと感覚を合わせる
constexpr float EDGE_SCROLL_BAND_WIDTH = GRID_CELL_SIZE;
//内側の帯（画面端から1〜2ブロック分）のスクロール速度（px/秒）。微調整用のゆっくりした速度
constexpr float EDGE_SCROLL_SPEED_SLOW = 600.0f;
//外側の帯（画面端から1ブロック分以内、および画面外）のスクロール速度（px/秒）。一気に流したい時用
constexpr float EDGE_SCROLL_SPEED_FAST = 1200.0f;

//----------------------------------------
//BlockShape（ブロックの形を求める共通の関数）が使う定数（第11週-M2。共通事項4.4）
//----------------------------------------

//この比率以上なら「正方形」とみなし、1マスいっぱいに引き伸ばして描く（最大3%の引き伸ばしを許容する）
constexpr float BLOCK_SHAPE_SQUARE_TOLERANCE = 0.97f;

//描く矩形・当たり判定の最小の厚み（マス単位の割合）。これより薄い辺は中心を保ったまま広げる
constexpr float BLOCK_SHAPE_MIN_THICKNESS = 1.0f / 16.0f;

//不透明とみなすアルファ値のしきい値。アルファテスト（M5のシェーダー）と外接矩形の算出（M4）で必ず同じ値を使うこと
constexpr float ALPHA_TEST_THRESHOLD = 0.5f;

//外部から追加された画像アセットを探索する対象フォルダのパス（第6週-M1で新規追加）
constexpr const char* EXTERNAL_IMAGE_PATH = "asset/image/ExternalImageFolder/";

//外部画像として読み込める幅・高さの上限ピクセル数（第10週-M1で新規追加）
//これを超える画像はGPUメモリを大きく食う上、実用上も使われないため登録しない
//（.metaに記録済みの画像サイズで判定するので、巨大な画像を実際にデコードする前に弾ける）
constexpr int EXTERNAL_TEXTURE_MAX_PIXEL = 4096;

//----------------------------------------
//外部画像フォルダの自動監視まわりの定数（第10週-M3）
//----------------------------------------

//静止待ち（秒）：最後の通知から、これだけ時間が経てば「変化が落ち着いた」とみなす
constexpr float WATCH_QUIET_SECONDS = 0.5f;
//最大待ち時間（秒）：最初の通知から、これだけ経てば静止を待たずに再スキャンする
constexpr float WATCH_MAX_WAIT_SECONDS = 3.0f;
//自動再スキャンの間隔の初期値（秒）
constexpr float WATCH_BASE_INTERVAL_SECONDS = 0.5f;
//間隔延長の上限（秒）
constexpr float WATCH_MAX_INTERVAL_SECONDS = 10.0f;
//差分なし・.meta書き込みありがこの回数続いたら自動停止する
constexpr int WATCH_AUTO_STOP_COUNT = 3;
//リトライの間隔の初期値（秒）
constexpr float RETRY_BASE_INTERVAL_SECONDS = 1.0f;
//変化の無い失敗がこの回数に達したら、リトライを諦めて通知する
constexpr int RETRY_MAX_FAILURE_COUNT = 3;

//ステージセーブデータの識別用マジックナンバー
//4文字の英字「FSMD」(.Frontiore_StageMakerData)を1バイトずつ、uint32_tの4バイトに詰め込んだもの
//ロード時にこの値と一致するかを確認し、違うファイルの誤読み込みを防ぐための保険
constexpr uint32_t STAGE_SAVE_MAGIC_NUMBER =
(static_cast<uint32_t>('F') << 24)  //1バイト目（最上位バイト）
| (static_cast<uint32_t>('S') << 16)  //2バイト目
| (static_cast<uint32_t>('M') << 8)   //3バイト目
| (static_cast<uint32_t>('D'));       //4バイト目（最下位バイト、シフトなし）


//metaファイルの識別用マジックナンバー
//4文字の英字「FAMD」(.Frontiore_AssetMetaData)を1バイトずつ、uint32_tの4バイトに詰め込んだもの
//ロード時にこの値と一致するかを確認し、違うファイルの誤読み込みを防ぐための保険
constexpr uint32_t ASSET_META_MAGIC_NUMBER =
(static_cast<uint32_t>('F') << 24)  //1バイト目（最上位バイト）
| (static_cast<uint32_t>('A') << 16)  //2バイト目
| (static_cast<uint32_t>('M') << 8)   //3バイト目
| (static_cast<uint32_t>('D'));       //4バイト目（最下位バイト、シフトなし）

//アセットのmetaファイルの現行バージョン
//第11週-M4：v2（originHash・ピボット・微調整量を追加）に更新
constexpr int Now_AssetMetaVersion = 2;

//デフォルトの保存先パス
constexpr const char* SAVE_PATH = "asset/bin/data/SaveDataFolder/TestStage.bin";

//メインゲームの直接プレイ専用の保存パス（エディタのCtrl+Sとは別ファイル）
constexpr const char* MAIN_SAVE_PATH = "asset/bin/data/SaveDataFolder/PrototypeStage.bin";

//テストプレイ用の保存先パス
constexpr const char* TESTPLAY_SAVE_PATH = "asset/bin/data/SaveDataFolder/TestPlayStage.bin";

//デバッグ用JSON出力先フォルダ（第6週-M3で追加。変更したい場合はここを書き換える）
constexpr const char* DEBUG_JSON_OUTPUT_FOLDER = "asset/bin/data/SaveDataFolder/";

//【AL-1 Act17】パラメータ調整のCSV（既定値から変えた値だけを書く差分ファイル）のパス
//起動時に読む（リリースでも読む）。F8の窓の「保存」で書く。フォルダが無ければ保存時に作る
constexpr const char* TUNING_CSV_PATH = "asset/bin/data/TuningData/TuningParams.csv";

//【AL-7 A1】アニメーションファイル（キャラごとのJSON）の置き場所
//ファイル名は「キャラ名.json」（キャラ名はAct17のCSVと同じ英字。例：CAESIUS.json）。ファイルが無いキャラは「アニメーション無し」
constexpr const char* ANIMATION_DATA_FOLDER = "asset/bin/data/Animation/";

//外部から入れた画像のブロックフォルダー
constexpr const char* ASSET_FOLDER_BLOCK_PATH = "asset/image/ExternalImageFolder/Block/";

//外部から入れた画像のブロックフォルダー
constexpr const char* ASSET_FOLDER_ENEMY_PATH = "asset/image/ExternalImageFolder/Enemy/";

//ProjectileSpawnDataのshotCount上限値（第7週-Act3にて新規追加）
//クランプ処理自体はPlayerActor側で行うため、この定数はその際の上限値として参照する
constexpr int MAX_PROJECTILE_SHOT_COUNT = 5;

//----------------------------------------
//描画Zのオフセット（第13週-M2）
//----------------------------------------
//
//インゲームのワールド描画では、Z座標を以下の式で決める。
//
//　描画Z ＝ SlotToWorldZ(所属レイヤー, 所属depth) ＋ 種別ごとの微小オフセット
//
//1スロットの幅は GRID_CELL_SIZE（64px）なので、
//数px程度のオフセットなら同じスロット内に収まり、隣のスロットへはみ出さない。
//
//★マイナスが手前★
//奥＝+Z（Zが大きいほどカメラから遠い）で運用しているため、
//手前に出したいものはマイナス方向へずらす。
//
//★同一スロット内での前後関係を決めるためのもの★
//レイヤーやdepthが違うものの前後は SlotToWorldZ() が決めるので、
//ここで扱うのは「同じスロットにいるもの同士」の並びだけ。
constexpr float DRAW_OFFSET_Z_TERRAIN = 0.0f;   //地形ブロック（基準）
constexpr float DRAW_OFFSET_Z_PLAYER = -1.0f;   //プレイヤー
constexpr float DRAW_OFFSET_Z_ENEMY = -2.0f;   //敵
constexpr float DRAW_OFFSET_Z_BULLET = -3.0f;   //弾（Projectile）
constexpr float DRAW_OFFSET_Z_GIMMICK = -4.0f;   //ギミック
constexpr float DRAW_OFFSET_Z_HITBOX = -5.0f;   //攻撃判定・判定可視化
constexpr float DRAW_OFFSET_Z_EFFECT_MARK = -6.0f; //【AL-3 10A1】演出の仮の印・状態に付く印（一番手前。フェーズ③の最後に描く）

//----------------------------------------
//投影行列のパラメータ（第13週-M1）
//----------------------------------------

//正射影のニア・ファークリップ面
//Rendererと EditorCoordinateConverter の双方がこの定数を参照することで、
//片方だけ変更してマウスのクリック位置がズレる事故を防ぐ
constexpr float ORTHO_NEAR_Z = 0.0f;
constexpr float ORTHO_FAR_Z = 3.0f;

//透視投影のパラメータ（M2で実際に使用する。M1では定義のみ）
//縦画角（度）。ラジアン変換はRenderer側で行う
constexpr float PERSPECTIVE_FOV_DEGREE = 60.0f;
//ニアクリップ面。深度精度はニア面の距離に強く依存するため、できるだけ遠ざける
//（カメラからアクティブレイヤーまでが約780pxなので、300程度まで離してよい）
constexpr float PERSPECTIVE_NEAR_Z = 300.0f;
//ファークリップ面。最奥レイヤーが収まる距離
constexpr float PERSPECTIVE_FAR_Z = 3000.0f;

//----------------------------------------
//立方体描画のパラメータ（第13週-M1）
//----------------------------------------

//立方体の面ごとの明るさ（頂点カラーへ焼き込む）
//★必ず1.0以下にすること★
//最終色は「テクスチャ色 × 頂点カラー × 定数バッファ色」で計算され、
//出力先が8bit UNORMのため1.0を超えた分は白に切り詰められる。
//外部PNG対応（第10週）後、明るい画像を持ち込まれた際に白飛びするのを防ぐため、
//「最も明るい面を1.0とし、他を下げる」減算的な方式を採る
constexpr float CUBE_LIGHT_TOP = 1.00f; //上面（光が当たる面）
constexpr float CUBE_LIGHT_FRONT = 0.87f; //正面（プレイヤーが主に見る面）
constexpr float CUBE_LIGHT_SIDE = 0.65f; //左面・右面
constexpr float CUBE_LIGHT_BACK = 0.55f; //背面（ほぼ見えない）
constexpr float CUBE_LIGHT_BOTTOM = 0.50f; //下面（ほぼ見えない）

//背面法アウトラインの殻の拡大率（1.06倍で約2px相当）
constexpr float CUBE_OUTLINE_SCALE = 1.10f;

//----------------------------------------
//背景の描画Z（第13週-M2）
//----------------------------------------
//背景と暗幕は正射影（フェーズ①）で描くため、
//SlotToWorldZ()とは無関係な独自のZを持つ。
//正射影のZ範囲（ORTHO_NEAR_Z 〜 ORTHO_FAR_Z）に収まる値にすること
constexpr float BACKGROUND_DRAW_Z = 0.5f;          //背景プリセット
constexpr float BACKGROUND_OVERLAY_DRAW_Z = 0.5f;  //暗幕オーバーレイ

//----------------------------------------
//エディタの描画Z（第13週-M2）
//----------------------------------------
//エディタは正射影＋深度なしのまま据え置くため、
//前後関係は描画順で決まり、Z値は実質的な意味を持たない。
//ただし将来の混乱を避けるため、従来の値をそのまま定数化しておく
constexpr float EDITOR_DRAW_Z_EMPTY = 0.4f;   //空白マスパネル
constexpr float EDITOR_DRAW_Z_BLOCK = 0.5f;   //ブロック
constexpr float EDITOR_DRAW_Z_GRID = 0.5f;   //グリッド線
constexpr float EDITOR_DRAW_Z_RECT_PREVIEW = 0.2f;   //範囲ドラッグプレビュー
constexpr float EDITOR_DRAW_Z_PLACEMENT_PREVIEW = 0.3f;   //第11週-M3：配置前のマウス追従プレビュー（ブロック・グリッド線より手前、UIより奥）
constexpr float EDITOR_DRAW_Z_GHOST_BACK = 0.38f;   //第12週-M2：他のスロットの透かし（奥にある物の灰色の塗り）
constexpr float EDITOR_DRAW_Z_GHOST_FRONT = 0.35f;  //第12週-M2：他のスロットの透かし（手前にある物の外周の紫の枠）

//----------------------------------------
//エディタの操作感の調整値（第11週-M7）
//----------------------------------------
//★実行中は直接使わず、sceneEditorのEditorFeelTuning（m_tuning）の初期値としてだけ使う★
//（デバッグビルドではF8の調整ウィンドウで値を変えられるため。変えた値を反映させるには構造体側を読む必要がある）
constexpr float EDITOR_PRESS_HOLD_SECONDS = 0.5f;            //長押しのしきい値（秒）。これを超えて押し続けると1個移動になる
constexpr float EDITOR_PRESS_GAUGE_APPEAR_RATIO = 0.5f;      //円のゲージが出始める割合（しきい値に対する。0.5なら半分の時間で出る）
constexpr float EDITOR_PRESS_GAUGE_FADE_SECONDS = 0.1f;      //円のゲージのフェードイン時間（秒）
constexpr float EDITOR_PRESS_GAUGE_RADIUS = 14.0f;           //円のゲージの半径（ピクセル）
constexpr float EDITOR_PRESS_GAUGE_THICKNESS = 3.0f;         //円のゲージの太さ（ピクセル）
constexpr float EDITOR_PRESS_GAUGE_OUTLINE_THICKNESS = 1.5f; //円のゲージの黒い縁取りの太さ（ピクセル。白い物の上でも見えるようにするため）
constexpr float EDITOR_MOVE_LIFT_OFFSET_RATIO = 0.15f;       //移動中に本体を浮かせる量（マス1個の大きさに対する割合）
constexpr float EDITOR_MOVE_LIFT_SCALE = 1.08f;              //移動中に本体を大きく描く拡大率
constexpr float EDITOR_MOVE_ORIGIN_DIM_ALPHA = 0.45f;        //移動中、元の位置を暗くする黒い板の濃さ（α）
constexpr float EDITOR_MOVE_LANDING_FRAME_THICKNESS = 2.0f;  //1個移動の着地点を囲む白い枠の太さ（ピクセル）
constexpr float EDITOR_GHOST_BACK_ALPHA_NEAR = 0.35f;        //第12週-M2：奥の透かし：一番近いスロットの物の濃さ（α）
constexpr float EDITOR_GHOST_BACK_ALPHA_FAR = 0.10f;         //第12週-M2：奥の透かし：一番遠いスロットの物の濃さ（α）
constexpr float EDITOR_GHOST_FRONT_ALPHA = 0.80f;            //第12週-M2：手前の透かし：紫の枠の濃さ（α）
constexpr float EDITOR_GHOST_FRONT_THICKNESS = 2.0f;         //第12週-M2：手前の透かし：紫の枠の太さ（ピクセル）

//エディタのマウス逆変換で使う「配置平面のZ」
//EditorCoordinateConverter::ScreenToWorld() の第2引数に渡す
constexpr float EDITOR_PLACE_PLANE_Z = 0.5f;


//【第13週-M2】カメラからアクティブレイヤー中心までの距離（ピクセル）
//
//透視投影の縦画角60度のとき、画面の縦900pxがちょうど収まる距離は
//　900 ÷ (2 × tan(30度)) ≒ 779.4px
//となる。これを基準値としている（約12.2ブロック分）。
//
//★見た目の奥行き感は、この値と画角で調整すること★
//Zの間隔（1スロット＝GRID_CELL_SIZE）は絶対に変えない。
//Zの間隔を動かすと、企画書の「各レイヤーの奥行きの幅は5ブロック分」と
//噛み合わなくなり、depth差1が「1ブロック分の距離」でなくなって
//判定設計の根拠も消えてしまう
constexpr float CAMERA_LAYER_DISTANCE = 780.0f;

//【第16週-M2】カメラワークの定数
//見下ろし角度（X軸まわり。正で下を向く）の上限（度）。F8・CSVの値はこれを超えたら補正する
constexpr float CAMERA_PITCH_MAX_DEGREE = 30.0f;
//XYの追従で、目標までの残りがこれ未満（ピクセル）になったら目標ちょうどに揃える
constexpr float CAMERA_SNAP_EPSILON_PIXELS = 0.01f;
//見下ろし角度を寄せる時、目標までの残りがこれ未満（度）になったら目標ちょうどに揃える
constexpr float CAMERA_SNAP_EPSILON_DEGREE = 0.001f;

//【第16週-M3】画面の揺れの、上限と倍率のさらに上の制限。F8・CSVの値はこれを超えたら補正する
//最大の揺れ（上限1マス × 倍率2 ＝ 2マス）が、描画カリングの余裕 VIEWABLE_RANGE_EXTRA_MARGIN（5マス）に必ず収まるように
//（制限が無いと、CSVに大きな倍率が書かれた時に揺れが余裕を突き抜け、画面端の物が消える）
constexpr float CAMERA_SHAKE_MAX_CELLS_LIMIT = 1.0f; //揺れの上限（マス）の制限
constexpr float CAMERA_SHAKE_SCALE_LIMIT = 2.0f;     //揺れの倍率の制限


//【第13週-M2 Step10】描画カリング範囲の余裕マス数
//
//距離比から算出した必要量に、さらにこの値を上乗せする。
//「足りているか」は画面端を注視して目視確認するしかなく見落としやすいため、
//必要量より明確に大きく取っておく。
//パフォーマンスは完全埋没判定（M3）とレイヤー単位のスキップで吸収できる
constexpr int VIEWABLE_RANGE_EXTRA_MARGIN = 5;

//【第13週-M3】地形・ギミック判定で許容するdepthインデックスの差
//
//追記メモ40行目（第3週-M2にて決定）の
//「完全一致だけでなく、自分のdepthの前後1（計3マス分、|depthA - depthB| ≦ 1）
//　まで判定対象に含める」に対応する。
//
//※攻撃判定は ComboStepData の depthRangeFront / depthRangeBack を使うため、
//　この定数は使わない（段ごとに個別指定できる仕様を維持するため）
	//【変更】depth完全一致を必須にする
	//隣のdepthの地形に乗れてしまうのを防ぐ
constexpr int TERRAIN_DEPTH_RANGE = 0;

//【depth の凍結】depth（ミニレイヤー）5段を凍結し、各レイヤーの Depth_Middle だけを使うか
//true ：各レイヤーの Middle だけ（実質3スロット）。Middle 以外に置いた物は、データも保存も残すが、描かない・当たらない
//false：今まで通り 3レイヤー×5depth（15スロット）
//★このスイッチを見るのは IsDepthActive()（BlockData.cpp）の1か所だけ★（ほかは全部その関数に聞く）
constexpr bool DEPTH_FROZEN_TO_MIDDLE = true;

//【第13週-M3】レイヤーの表示制御用パラメータ
//
//手前レイヤーの12辺ラインの色
//★「実体ではない補助表示」だと直感的に伝わる色にする★
//黒だと実体のように見えてしまうため、明るいグレーにする
constexpr float LAYER_WIREFRAME_COLOR_R = 0.4f;
constexpr float LAYER_WIREFRAME_COLOR_G = 0.4f;
constexpr float LAYER_WIREFRAME_COLOR_B = 0.4f;
//
//奥のレイヤーの減衰率（定数バッファの色で全体を暗くする）
//アクティブより何段奥かに応じて掛ける
constexpr float LAYER_FADE_1_STEP = 0.7f;  //1つ奥
constexpr float LAYER_FADE_2_STEP = 0.5f;  //2つ奥

//【第13週-M3】クランプマージンの算出に使う、想定スロット差
//
//★何のための値か★
//ClampPos() は「画面には SCREEN_HEIGHT 分のワールドが映る」という
//正射影の前提で書かれているが、これが成立するのはアクティブレイヤーだけ。
//手前のレイヤー・depthは拡大されて映るため、画面外へはみ出す。
//ステージ端でカメラがクランプされると、それを画面内へ戻せなくなる。
//
//「アクティブから何スロット手前まで、画面内に収めたいか」を指定する。
//値が大きいほどマージンが増え、カメラがステージ外まで動けるようになる。
//
//──── 値ごとのマージン（カメラ距離780pxの場合）────
//　 3スロット → はみ出し  約 87px
//　 5スロット → はみ出し 約 135px
//　 7スロット → はみ出し 約 258px
//　10スロット → はみ出し 約 415px
//　12スロット → はみ出し 約 645px
//───────────────────────────────
//
//★トレードオフ★
//大きくすると手前のレイヤーが見切れなくなるが、
//そのぶんステージ外（地形が途切れた領域）が画面に映りやすくなる。
//背景プリセットが敷いてあれば黒にはならないが、地形は途切れる
constexpr float CLAMP_MARGIN_SLOT_COUNT = 3.0f;

//トースト通知（成功・失敗）のフォント拡大率（第10週-M1）
//画像名入りの失敗通知など、長めの文言でも読みやすくするため通常のUIより大きくする
constexpr float TOAST_FONT_SCALE = 1.5f;

//トースト通知の折り返し幅（画面幅に対する割合。第10週-M1）
//この幅を超える長さの文言は折り返して表示する
constexpr float TOAST_WRAP_WIDTH_RATIO = 0.5f;