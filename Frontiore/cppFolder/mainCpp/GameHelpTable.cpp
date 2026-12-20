#include "../../headerFolder/mainHeader/GameHelpTable.h"

//========================================
//【AL-3】メインゲームの操作説明の表（エディタの EditorHelpTable.cpp と同じ作り）
//========================================

const std::vector<GameHelpEntry>& GetGameHelpTable() {

	//表は、関数の中のstatic constな変数として作り、その参照を返す
	//・最初にこの関数が呼ばれたときに1回だけ作られる（毎フレーム作り直さない）
	//・他のファイルの静的な変数との「初期化の順番」の問題も起きない
	//
	//C++20の機能：指示付き初期化（{ .category = ..., .keyText = ... } の形）
	//★書く順番は、構造体（GameHelpEntry）のメンバの宣言順と同じでなければならない（順番が違うとコンパイルエラー）★
	//★途中のメンバは省略できる。省略したメンバは、構造体に書いた既定値（showInQuick = false 等）になる★
	//
	//★行は項目（GameHelpCategory）の順に並べること（F1の見出しは、項目が切り替わった位置に出すため）★
	static const std::vector<GameHelpEntry> table = {

		//----------------------------------------
		//移動
		//----------------------------------------
		{ .category = GameHelpCategory::Move, .keyText = "←→／A・D／左スティック・十字キー", .shortText = "左右移動",
		  .longText = "左右に移動します。攻撃中は自分では移動できません（踏み込みのある攻撃は、その分だけ前へ出ます）。",
		  .showInQuick = true },
		{ .category = GameHelpCategory::Move, .keyText = "Space／Aボタン", .shortText = "ジャンプ",
		  .longText = "地面にいる時にジャンプします。長押しすると高く跳びます。攻撃中でも、ジャンプで攻撃を中断できます。",
		  .showInQuick = true },
		{ .category = GameHelpCategory::Move, .keyText = "↑↓／W・S／左スティック・十字キー", .shortText = "depthを奥へ／手前へ",
		  .longText = "同じレイヤーの中で、奥行き（depth）を1つ奥へ（↑）／手前へ（↓）移動します（端で止まります）。ヒットストップで止まっている間に押した上下は使われません。",
		  .showInQuick = true },

		//----------------------------------------
		//攻撃
		//----------------------------------------
		{ .category = GameHelpCategory::Attack, .keyText = "Z／左クリック／Xボタン", .shortText = "通常攻撃",
		  .longText = "通常攻撃のコンボを出します。受付中にもう一度押すと次の段へつながります。受付の少し前に押した分も、受付が開いた瞬間に出ます（先行入力）。ヒットストップで止まっている間に押した分は、動き出した瞬間に出ます。",
		  .showInQuick = true },
		//【AL-3 10A1】スマッシュ
		//【AL-5 11A1】敵が飛んでいる間はチェイスになる（別の行にせず、スマッシュの行を書き換えた）
		{ .category = GameHelpCategory::Attack, .keyText = "X／Yボタン", .shortText = "スマッシュ（敵が飛んでいる間はチェイス）",
		  .longText = "敵を隣のレイヤーへ吹っ飛ばします。押してから判定が出るまでに↑（W）で奥へ、↓（S）で手前へ（何も押さなければ奥）。同時に押しても方向になります。出た時点でクールダウンが始まり（空振りでも）、HPの下のバーが溜まるまで使えません。通常攻撃の受付中に押すとスマッシュへつながり、スマッシュの受付中に通常攻撃を押すと1段目へつながります。【チェイス】吹っ飛んでいる敵がいる間は、スマッシュの代わりにチェイスになります。消えて敵の到着地点へ移り、着いた瞬間に一撃を当てます（移動中は無敵）。対象になる敵の上には赤い印が出ます。チェイスにクールダウンはありません。チェイスの受付中に通常攻撃で1段目、もう一度押すと（別の敵が飛んでいれば）2回目のチェイス、スライドでも離脱できます。",
		  .showInQuick = true },
		//【AL-5 11A2】スライド
		{ .category = GameHelpCategory::Attack, .keyText = "C／Bボタン＋↑↓", .shortText = "スライド",
		  .longText = "隣のレイヤーの同じdepthへ移ります（↑で奥、↓で手前）。移動中は無敵で、敵に狙われません。Cを押している間は↑↓がスライドの方向になり、depth移動になりません（頭の上に紫の印が出ます。↑↓を押しながらCを押しても出ます）。↑↓でdepth移動した直後に押すと、そのdepth移動を取り消した位置から移ります。行き先が塞がっている・端のレイヤーなら出ません（クールダウンも始まりません）。攻撃の受付中に押すとスライドへつながり、受付の前に押した分は受付が開いた瞬間か段が終わった瞬間に出ます。出た時点でクールダウンが始まります。",
		  .showInQuick = true },
		//【AL-6 13A2】必殺技
		{ .category = GameHelpCategory::Attack, .keyText = "V／RBボタン", .shortText = "必殺技（ゲージ満タンの時）",
		  .longText = "ゲージが満タンの時に押すと、画面に映っている同じレイヤーの敵（全depth）に一斉に当たり、敵の弾を消し、壊れるギミックを壊します。押した瞬間にゲージを全部使い、画面全体が止まって1枚絵が出ます。満タンでない時に押すと、ゲージが光るだけです。ゲージは攻撃を当てると溜まり、死んで復活しても残ります。攻撃の受付中に押すと必殺技へつながり、受付の前に押した分は受付が開いた瞬間か段が終わった瞬間に出ます（その時に満タンでなければ出ません）。",
		  .showInQuick = true },

		//----------------------------------------
		//シーン
		//----------------------------------------
		{ .category = GameHelpCategory::Scene, .keyText = "Backspace／エディタへ戻るボタン", .shortText = "エディタへ戻る",
		  .longText = "エディタへ戻ります（テストプレイ中だけ）。",
		  .showInQuick = true, .testPlayOnly = true },
		{ .category = GameHelpCategory::Scene, .keyText = "T", .shortText = "タイトルへ戻る",
		  .longText = "タイトルへ戻ります。",
		  .showInQuick = true },
		{ .category = GameHelpCategory::Scene, .keyText = "Esc", .shortText = "アプリの終了",
		  .longText = "アプリを終了します。" },

		//----------------------------------------
		//ヘルプ
		//----------------------------------------
		{ .category = GameHelpCategory::Help, .keyText = "F1", .shortText = "操作説明の表示切替",
		  .longText = "画面左下の操作説明の表示を切り替えます。",
		  .showInQuick = true },
		{ .category = GameHelpCategory::Help, .keyText = "F2", .shortText = "詳細ガイドを開く／閉じる",
		  .longText = "このガイドを開く／閉じます。開いている間はゲームが止まります。",
		  .showInQuick = true },

		//----------------------------------------
		//デバッグ（デバッグビルドのみ）
		//----------------------------------------
		{ .category = GameHelpCategory::Debug, .keyText = "F6", .shortText = "キャラ切替",
		  .longText = "操作するキャラを CAESIUS ⇄ NOIR で切り替えます（動作確認用）。",
		  .showInQuick = true, .debugOnly = true },
		{ .category = GameHelpCategory::Debug, .keyText = "F7", .shortText = "一時停止",
		  .longText = "ゲームの進行を一時停止／再開します。一時停止中は、パラメータ調整の窓の「1F送り」で1フレームずつ進められます。",
		  .showInQuick = true, .debugOnly = true },
		{ .category = GameHelpCategory::Debug, .keyText = "F8", .shortText = "パラメータ調整の窓",
		  .longText = "キャラ・敵・共通の値を実行中に変えられる窓を開く／閉じます。「保存」でファイルに残せます。「開発用」の欄では全体ストップをかけられます。",
		  .showInQuick = true, .debugOnly = true },
		//【AL-5 11A2】Q/Eの中身を「クールダウンを無視したスライド」に差し替えた
		{ .category = GameHelpCategory::Debug, .keyText = "Q／E", .shortText = "クールダウンなしのスライド（開発用）",
		  .longText = "奥（Q）／手前（E）のレイヤーへスライドします。クールダウンを無視する以外は、普通のスライドと同じです（行き先に置けなければ不発）。文字入力中は効きません。",
		  .debugOnly = true },
		{ .category = GameHelpCategory::Debug, .keyText = "Ctrl＋J", .shortText = "デバッグ用JSON出力",
		  .longText = "テストプレイ中のステージデータを、デバッグ用のJSONとして出力します。",
		  .debugOnly = true },
	};

	return table;
}

const char* GetGameHelpCategoryName(GameHelpCategory category) {
	switch (category) {
	case GameHelpCategory::Move:   return "移動";
	case GameHelpCategory::Attack: return "攻撃";
	case GameHelpCategory::Scene:  return "シーン";
	case GameHelpCategory::Help:   return "ヘルプ";
	case GameHelpCategory::Debug:  return "デバッグ";
	default:                       return "不明";
	}
}

bool IsGameHelpEntryVisible(const GameHelpEntry& entry, bool isTestPlay) {
	//テストプレイ中だけの操作は、テストプレイ中でなければ出さない（その操作自体が効かないため）
	if (entry.testPlayOnly && !isTestPlay) {
		return false;
	}

#ifdef _DEBUG
	//デバッグビルド：デバッグ限定の行も出す
	return true;
#else
	//リリースビルド：デバッグ限定の行だけ出さない（その操作自体がリリースビルドには無いため）
	return !entry.debugOnly;
#endif
}

std::vector<GameHelpCategory> BuildVisibleGameHelpCategories(bool isTestPlay) {

	std::vector<GameHelpCategory> result;
	const std::vector<GameHelpEntry>& table = GetGameHelpTable();

	//項目を並び順に1つずつ見て、見える行を1つでも持っていれば一覧に入れる
	for (int i = 0; i < static_cast<int>(GameHelpCategory::Count); ++i) {
		const GameHelpCategory category = static_cast<GameHelpCategory>(i);

		for (const GameHelpEntry& entry : table) {
			if (entry.category == category && IsGameHelpEntryVisible(entry, isTestPlay)) {
				result.push_back(category);
				break; //1つ見つかれば十分（この項目は出す）
			}
		}
	}

	return result;
}
