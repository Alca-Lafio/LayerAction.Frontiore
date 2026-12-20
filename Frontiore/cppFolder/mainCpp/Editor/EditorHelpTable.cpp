#include "../../../headerFolder/mainHeader/Editor/EditorHelpTable.h"

//========================================
//第11週-M7：エディタの操作説明の表（仕様書10-4）
//========================================

const std::vector<HelpEntry>& GetEditorHelpTable() {

	//表は、関数の中のstatic constな変数として作り、その参照を返す
	//・最初にこの関数が呼ばれたときに1回だけ作られる（毎フレーム作り直さない）
	//・他のファイルの静的な変数との「初期化の順番」の問題（どちらが先に作られるか分からない問題）も起きない
	//
	//C++20の機能：指示付き初期化（{ .category = ..., .keyText = ... } の形）
	//「どの値がどのメンバに入るか」を名前で書けるので、trueとfalseが並んでも読み間違えない
	//★書く順番は、構造体（HelpEntry）のメンバの宣言順と同じでなければならない（順番が違うとコンパイルエラー）★
	//★途中のメンバは省略できる。省略したメンバは、構造体に書いた既定値（showInQuick = false 等）になる★
	//
	//★行は項目（HelpCategory）の順に並べること（F1の見出しは、項目が切り替わった位置に出すため）★
	static const std::vector<HelpEntry> table = {

		//----------------------------------------
		//配置・編集
		//----------------------------------------
		{ .category = HelpCategory::PlaceEdit, .keyText = "左クリック（空きマス）", .shortText = "配置",
		  .longText = "空いているマスに、アクティブな物（ブロック／ギミック）を置きます。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "左クリック（置いてある物）", .shortText = "上書き",
		  .longText = "置いてある物を、アクティブな物に置き換えます。ギミックの一部をクリックした場合は、そのギミックが丸ごと消えます。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "左長押し（置いてある物）", .shortText = "1個移動",
		  .longText = "押し続けてカーソルの周りの円が一周したら掴めます。ドラッグして離すと移動します。掴んでいる間の右クリックで取り消し。移動先の物は上書きします（「移動：上書きしない」で切替）。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "右クリック", .shortText = "削除",
		  .longText = "クリックしたマスの物を削除します。ギミックは丸ごと消えます。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "Shift＋左ドラッグ", .shortText = "範囲塗りつぶし",
		  .longText = "範囲をアクティブな物で塗ります。基本は上書き（掛かるギミックは丸ごと消える）。「範囲塗り：空きマスだけ」がオンなら空きマスだけ塗ります。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "Shift＋右ドラッグ", .shortText = "範囲削除",
		  .longText = "範囲の中身をまとめて削除します。範囲に掛かるギミックは丸ごと消えます。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "Ctrl＋左クリック", .shortText = "スポイト",
		  .longText = "置いてある画像・ギミックの設定を、アクティブ側へ写します。" },
		{ .category = HelpCategory::PlaceEdit, .keyText = "Ctrl＋Z／Ctrl＋Y", .shortText = "元に戻す／やり直す",
		  .longText = "直前の操作を元に戻す／やり直します。上書き・範囲塗りも1回で丸ごと戻ります。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "Ctrl＋Delete（長押し）", .shortText = "一括削除パネル",
		  .longText = "1：全体／2：レイヤー／3：depth を削除します。★Ctrlを先に押してください（Deleteが先だと選択範囲の削除になります）★スタート・ゴールは消えません。" },
		//【第15週-M0】スタート・ゴール
		{ .category = HelpCategory::PlaceEdit, .keyText = "スタート・ゴール（125・127番）", .shortText = "スタート・ゴールを置く",
		  .longText = "カテゴリ「スタート・ゴール」で種類を選び、クリックしたマスを足元にして置きます（各1個まで。占有は横3×縦4）。置き直すと古い方が消えて移ります（Undo1回で元に戻ります）。右クリックで消えます。一括削除では消えません。占有範囲には、同じスロットの他の物を置けません（赤で表示）。スタートとゴールは同じスロットで重ねられません。",
		  .showInQuick = true },
		{ .category = HelpCategory::PlaceEdit, .keyText = "クリア条件（左上のパネル）", .shortText = "クリア条件の選択",
		  .longText = "「ゴール到達」「敵全滅」から選びます。選び直しはCtrl＋Zで戻せます。ゴール到達でない時、置いたゴールは半透明で表示され、プレイ中は使われません。ゴールが無い時は、プレイ中だけ右下を仮のゴールにします。" },

		//----------------------------------------
		//選択モード
		//----------------------------------------
		{ .category = HelpCategory::Selection, .keyText = "V", .shortText = "選択モードの切替",
		  .longText = "選択モードを切り替えます。選択モード中は配置・削除・スポイトを行いません。",
		  .showInQuick = true },
		{ .category = HelpCategory::Selection, .keyText = "左クリック／左ドラッグ", .shortText = "選択・まとめて移動",
		  .longText = "左クリック：1マス選択／範囲の外から左ドラッグ：範囲選択／範囲の中から左ドラッグ：まとめて移動（移動先の物は上書き。「移動：上書きしない」で切替）" },
		{ .category = HelpCategory::Selection, .keyText = "右クリック／Delete", .shortText = "選択を外す／中身を削除",
		  .longText = "右クリック：選択を外す（移動中なら取り消し）／Delete：選択範囲の中身を削除（Ctrl＋Zで戻せます）" },

		//----------------------------------------
		//カメラ・表示
		//----------------------------------------
		{ .category = HelpCategory::CameraView, .keyText = "WASD／矢印キー", .shortText = "カメラ移動",
		  .longText = "カメラを動かします。",
		  .showInQuick = true },
		{ .category = HelpCategory::CameraView, .keyText = "中ボタンドラッグ", .shortText = "カメラ移動",
		  .longText = "ドラッグした方向へカメラを動かします。" },
		{ .category = HelpCategory::CameraView, .keyText = "エッジスクロール", .shortText = "ドラッグ中に画面端でカメラが流れる",
		  .longText = "範囲塗り・範囲削除・移動などのドラッグ中に、カーソルを画面の端へ寄せると、カメラがその方向へ流れます。" },
		{ .category = HelpCategory::CameraView, .keyText = "G", .shortText = "グリッド線の表示切替",
		  .longText = "グリッド線の表示・非表示を切り替えます。" },
		{ .category = HelpCategory::CameraView, .keyText = "H", .shortText = "UIエリアの表示切替",
		  .longText = "上・右のUIエリアの表示・非表示を切り替えます。" },

		//----------------------------------------
		//レイヤー
		//----------------------------------------
		{ .category = HelpCategory::Layer, .keyText = "Shift＋Q／E", .shortText = "レイヤーを奥へ／手前へ",
		  .longText = "編集するレイヤーを奥へ／手前へ切り替えます（端で止まります）。",
		  .showInQuick = true },
		{ .category = HelpCategory::Layer, .keyText = "Shift＋W／S", .shortText = "depthを奥へ／手前へ",
		  .longText = "編集するdepth（ミニレイヤー）を奥へ／手前へ切り替えます（端で止まります）。",
		  .showInQuick = true },
		//第12週-M1：編集スロット切替パネル
		{ .category = HelpCategory::Layer, .keyText = "左上のパネル", .shortText = "スロットを直接切替",
		  .longText = "左上のパネルのボタンを押すと、そのレイヤー・depthへ直接切り替わります。左が手前、右が奥です。「*」は何か置いてあるスロットです。ドラッグ中・一括削除パネル中は押せません。",
		  .showInQuick = true },
		//第12週-M2：他のスロットの透かし
		{ .category = HelpCategory::Layer, .keyText = "X", .shortText = "透かしの表示切替",
		  .longText = "他のスロットに置いてある物を透かして表示します。奥にある物は空きマスに灰色で（近いほど濃く）、手前にある物は紫の枠で囲みます。透かしには触れません（配置・選択の対象外）。左上のパネルのチェックボックスでも切り替えられます。エディタに入り直すとオンに戻ります。",
		  .showInQuick = true },

		//----------------------------------------
		//パレット
		//----------------------------------------
		{ .category = HelpCategory::Palette, .keyText = "画像をクリック", .shortText = "アクティブ画像の切替",
		  .longText = "上のエリアの2段目（このステージで使っている画像）と、右パネル（全画像の一覧）のどちらからでも選べます。" },
		{ .category = HelpCategory::Palette, .keyText = "画像を右クリック", .shortText = "画像の設定",
		  .longText = "外部画像のピボット（描画の基準点）を調整するウィンドウを開きます。" },
		{ .category = HelpCategory::Palette, .keyText = "「範囲塗り：空きマスだけ」", .shortText = "範囲塗りの挙動の切替",
		  .longText = "上のエリアの1段目のチェックボックス。オンにすると範囲塗りが空きマスだけを塗ります。エディタに入り直すとオフに戻ります。" },
		{ .category = HelpCategory::Palette, .keyText = "「移動：上書きしない」", .shortText = "移動の挙動の切替",
		  .longText = "上のエリアの1段目のチェックボックス。オンにすると、移動先が埋まっていたら移動できなくなります（邪魔なマスが赤く表示されます）。エディタに入り直すとオフに戻ります。" },

		//----------------------------------------
		//ファイル・シーン
		//----------------------------------------
		{ .category = HelpCategory::FileScene, .keyText = "Ctrl＋S", .shortText = "保存",
		  .longText = "現在のステージデータを保存します。",
		  .showInQuick = true },
		{ .category = HelpCategory::FileScene, .keyText = "Ctrl＋L", .shortText = "読み込み",
		  .longText = "保存済みのステージデータを読み込みます。" },
		{ .category = HelpCategory::FileScene, .keyText = "Space／テストプレイボタン", .shortText = "テストプレイ",
		  .longText = "今のステージでテストプレイを開始します。スタートがあればスタートから始まります。戻ってくると、出る直前の画面位置に戻ります。",
		  .showInQuick = true },
		//【第15週-M0】テストプレイのチェックボックス
		{ .category = HelpCategory::FileScene, .keyText = "「クリアしたらエディタへ戻る」", .shortText = "クリア後の自動の戻り",
		  .longText = "左上のパネルのチェックボックス。オンにすると、テストプレイでクリアした後、少し待ってからエディタへ戻ります（一時停止中は待ちません）。オフ（初期値）なら、クリアした後も遊び続けられます。アプリを起動し直すとオフに戻ります。" },
		{ .category = HelpCategory::FileScene, .keyText = "F5", .shortText = "外部画像フォルダの再読み込み",
		  .longText = "外部画像フォルダを読み込み直します。自動監視が止まったときも、これで再開できます。" },
		{ .category = HelpCategory::FileScene, .keyText = "T", .shortText = "タイトルへ戻る",
		  .longText = "タイトルへ戻ります。保存していない変更は失われます。" },
		{ .category = HelpCategory::FileScene, .keyText = "Esc", .shortText = "アプリの終了",
		  .longText = "アプリを終了します。" },

		//----------------------------------------
		//ヘルプ
		//----------------------------------------
		{ .category = HelpCategory::Help, .keyText = "F1", .shortText = "道具箱の「操作」タブを開く／戻る", //【ステージエディタの道具箱】
		  .longText = "右の道具箱の「操作」タブ（操作の早見）を開きます。もう一度押すと、前に開いていたタブに戻ります。",
		  .showInQuick = true },
		{ .category = HelpCategory::Help, .keyText = "F2", .shortText = "詳細ガイドを開く／閉じる",
		  .longText = "このガイドを開く／閉じます。ドラッグ中は開けません。",
		  .showInQuick = true },

		//----------------------------------------
		//デバッグ（デバッグビルドのみ）
		//----------------------------------------
		{ .category = HelpCategory::Debug, .keyText = "Ctrl＋J", .shortText = "デバッグ用JSON出力",
		  .longText = "ステージデータをデバッグ用のJSONとして出力します。",
		  .debugOnly = true },
		{ .category = HelpCategory::Debug, .keyText = "F8", .shortText = "調整ウィンドウ",
		  .longText = "長押しのしきい値・円のゲージ・移動の見た目の値を、実行中に変えられます（保存はされません）。",
		  .debugOnly = true },
		{ .category = HelpCategory::Debug, .keyText = "F9", .shortText = "外部画像の一覧",
		  .longText = "読み込み済みの外部画像を一覧表示します。",
		  .debugOnly = true },
	};

	return table;
}

const char* GetHelpCategoryName(HelpCategory category) {
	switch (category) {
	case HelpCategory::PlaceEdit:  return "配置・編集";
	case HelpCategory::Selection:  return "選択モード";
	case HelpCategory::CameraView: return "カメラ・表示";
	case HelpCategory::Layer:      return "レイヤー";
	case HelpCategory::Palette:    return "パレット";
	case HelpCategory::FileScene:  return "ファイル・シーン";
	case HelpCategory::Help:       return "ヘルプ";
	case HelpCategory::Debug:      return "デバッグ";
	default:                       return "不明";
	}
}

bool IsHelpEntryVisible(const HelpEntry& entry) {
#ifdef _DEBUG
	//デバッグビルド：すべての行を出す
	(void)entry; //引数を使わない分岐でも、「使っていない引数」の警告を出さないようにする
	return true;
#else
	//リリースビルド：デバッグ限定の行だけ出さない（その操作自体がリリースビルドには無いため）
	return !entry.debugOnly;
#endif
}

std::vector<HelpCategory> BuildVisibleHelpCategories() {

	std::vector<HelpCategory> result;
	const std::vector<HelpEntry>& table = GetEditorHelpTable();

	//項目を並び順に1つずつ見て、見える行を1つでも持っていれば一覧に入れる
	for (int i = 0; i < static_cast<int>(HelpCategory::Count); ++i) {
		const HelpCategory category = static_cast<HelpCategory>(i);

		for (const HelpEntry& entry : table) {
			if (entry.category == category && IsHelpEntryVisible(entry)) {
				result.push_back(category);
				break; //1つ見つかれば十分（この項目は出す）
			}
		}
	}

	return result;
}
