//===============================================================================
//include
//===============================================================================
#include "../../headerFolder/System/MainApplication.h" //クラスのヘッダー
#include "../../headerFolder/System/FPSController.h" //FPSを固定化してくれるクラス
#include "../../headerFolder/mainHeader/Game.h" //ゲーム本体が書かれたもの

//ウィンドウタイトルのテキストのリストとバージョン、後ゲームアイコンのIDが書かれているファイル
//正直、ここからバージョンを取れればバージョン違いが分かるんでは？
//「TitleVersion.h」の「struct TitleText title」内の一番下のもの（あるいは一番最新なもの）が一番最新のもの
// タイトルテキストは既に「LPCWSTR」型なんで、そのまま代入できるはず、多分
//バージョンアップデートは人力なんで忘れないでね
#include "../../headerFolder/System/TitleVersion.h"

//ImGuiのWin32メッセージハンドラを使うために読み込む
#include "imgui/imgui_impl_win32.h"

//imgui_impl_win32.h側で#if 0により無効化されている宣言を、
//<Windows.h>を既にインクルード済みのこのファイルへ手動でコピーする
//（Dear ImGui公式の運用方法。ヘッダー側のコメントにも同様の指示がある）
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

//===============================================================================

//ウィンドウクラスの名前
//本当にクラスの名前っぽい
//ウィンドウを作る時に必要な情報を纏めておくクラスの名前？
constexpr auto CLASS_NAME = TEXT("dot_Frontiore");

//===============================================================================
//static変数の宣言
//===============================================================================
HINSTANCE MainApplication::m_hInst; // インスタンスハンドル
HWND MainApplication::m_hWnd; // ウィンドウハンドル
uint32_t MainApplication::m_Width; // ウィンドウの横幅
uint32_t MainApplication::m_Height; // ウィンドウの縦幅


//===============================================================================
//関数の中身
//===============================================================================

MainApplication::MainApplication(uint32_t width, uint32_t height) {
	//ウィンドウサイズの初期化
	m_Height = height;
	m_Width = width;

	//タイマー制度を設定
	timeBeginPeriod(1);
}

MainApplication::~MainApplication() {
	//タイマー制度を元に戻す
	timeEndPeriod(1);
}

void MainApplication::RunApp() {
	//初期化を行い、成功すればメインループを始める
	//できればそのまま終わらせる
	if (InitApp()) {
		MainLoop();
	}

	UninitApp();
}

bool MainApplication::InitApp() {
	//COM（Component Object Model）を初期化する
	//DirectXTexのWIC系機能（画像サイズ取得・画像ロード）を使う前提として必要
	//アパートメントスレッドモデルで初期化（今回はシングルスレッドのゲームループのため）
	HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (FAILED(hrCom)) {
		//COM初期化に失敗した場合は、InitWindow()失敗時と同様に静かにfalseを返す
		return false;
	}

	//ウィンドウの初期化
	if (!InitWindow()) {
		//この場合は何かしらの関係で初期化の完遂がされていない
		return false;
	}
	return true;
}

void MainApplication::UninitApp() {
	// ウィンドウの終了処理.
	UninitWindow();
	//COMの終了処理（CoInitializeExと対で必ず呼ぶ）
	//他の終了処理より後、一番最後に呼ぶのが安全
	CoUninitialize();
}

bool MainApplication::InitWindow() {
	// インスタンスハンドルを取得.
	auto hInst = GetModuleHandle(nullptr);
	if (hInst == nullptr)
	{
		return false;
	}

	// インスタンスハンドル設定.
	m_hInst = hInst;

	// ウィンドウクラス情報をまとめる
	WNDCLASSEX wc = {};
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.style = CS_CLASSDC;
	//多分、呼ばれるウィンドウプロシージャ関数を決めてる
	wc.lpfnWndProc = WndProc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = m_hInst;
	//アイコン設定
	wc.hIcon = (HICON)LoadImage(hInst, MAKEINTRESOURCE(WINDOW_ICON_ID), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED); //アイコンを変更
	//カーソル設定
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wc.lpszMenuName = NULL;
	//クラスの名前
	wc.lpszClassName = CLASS_NAME;
	wc.hIconSm = (HICON)LoadImage(hInst, MAKEINTRESOURCE(WINDOW_ICON_ID), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);

	// ウィンドウの登録.
	if (!RegisterClassEx(&wc))
	{
		//出来なかったら戻る
		return false;
	}



	//やってること自体は下のサイズ変更と同じ
	//ただ、先にやるか後でやるかでコードの書き方が変わってくる

	//こっから==============================================
	// ウィンドウのサイズを設定.
	RECT rc = {};
	rc.right = static_cast<LONG>(m_Width);
	rc.bottom = static_cast<LONG>(m_Height);

	// ウィンドウサイズを調整.
	//WS_MINIMIZEBOXを追加（最小化は使えるようにしたいため）
	//WS_THICKFRAME（リサイズ枠）とWS_MAXIMIZEBOX（最大化）は意図的に外している
	//描画が1600x900固定で、WM_SIZE/ResizeBuffers()に未対応のため、
	//リサイズするとマウス座標と描画位置がズレてしまう
	auto style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	//タイトルバーや枠が食い込んで描画できる範囲が小さくなってしまうのを防ぐため
	AdjustWindowRect(&rc, style, FALSE);
	//ここまで==============================================
	/*
	//これを使う場合は下の「SCREEN_WIDTH」や「SCREEN_HEIGHT」をこれに変える
		rc.right - rc.left,
		rc.bottom - rc.top,
	*/

	// ウィンドウの情報をまとめる
	m_hWnd = CreateWindowEx(0,	// 拡張ウィンドウスタイル
		CLASS_NAME,				// ウィンドウクラスの名前
		title[(lastVersion - 1)].text, // ウィンドウの名前
		style,					// ウィンドウスタイル（142行目で計算したものを使う）
		CW_USEDEFAULT,			// ウィンドウの左上Ｘ座標
		CW_USEDEFAULT,			// ウィンドウの左上Ｙ座標
		rc.right - rc.left,			// ウィンドウの幅
		rc.bottom - rc.top,			// ウィンドウの高さ
		NULL,					// 親ウィンドウのハンドル
		NULL,					// メニューハンドルまたは子ウィンドウID
		hInst,				// インスタンスハンドル
		NULL);					// ウィンドウ作成データ

	if (m_hWnd == nullptr)
	{
		return false;
	}

	//やってること自体は上のサイズ変更と同じ
	//ただ、先にやるか後でやるかでコードの書き方が変わってくる
	/*
	//こっから==============================================
	// ウィンドウのサイズを修正
	RECT rc1, rc2;
	GetWindowRect(m_hWnd, &rc1); //ウインドウの矩形領域を取得
	GetClientRect(m_hWnd, &rc2); //クライアントの矩形領域を取得
	m_Width += ((rc1.right - rc1.left) - (rc2.right - rc2.left));
	m_Height += ((rc1.bottom - rc1.top) - (rc2.bottom - rc2.top));
	SetWindowPos(m_hWnd, NULL, 0, 0, m_Width, m_Height, (SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOMOVE)); //ウィンドウサイズを変更
	//ここまで==============================================
	*/

	// 指定されたウィンドウの表示状態を設定(ウィンドウを表示)
	ShowWindow(m_hWnd, SW_SHOWNORMAL);
	// ウィンドウの状態を直ちに反映(ウィンドウのクライアント領域を更新)
	UpdateWindow(m_hWnd);

	// ウィンドウにフォーカスを設定.
	//起動時にウィンドウを最前面に持ってくる
	SetFocus(m_hWnd);

	// 正常終了.
	return true;
}

void MainApplication::UninitWindow() {
	//ウィンドウクラスの登録解除を行う

	// ウィンドウの登録を解除.
	if (m_hInst != nullptr) {
		//アプリが終わるから「さっき登録した CLASS_NAME の登録を解除して、メモリなどの情報を綺麗さっぱり消去してください」とOSにお願いしているコード
		//レンタルスペース(OSのメモリ)を借りてイベントをやっていたが、イベントが終わったので、片付けと仕様終了の手続きを行った
		UnregisterClass(CLASS_NAME, m_hInst);
	}

	m_hInst = nullptr;
	m_hWnd = nullptr;
}

void MainApplication::MainLoop() {
	MSG msg = {};

	// ゲーム初期化
	Game game;
	game.Init(m_hWnd);

	// 高精度ゲームループ用のタイマーを生成する(目標60FPS)
	FPS timer(60);

	//第7週-M1〜第10週-M1で使っていたExternalImageFinderの動作確認用の一時コードは、
	//RootGameData::externalTextures（第10週-M1）という正式な組み込み先ができたため削除した
	//以後の動作確認はConsoleLoggerのログ（RootGameData::Init(HWND&)内から出る）で行う

	// ゲームループ
	while (true)
	{
		// 新たにメッセージがあれば
		if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			//Buttonの番号ではなく、実際のどの文字が入力されたのかを変換して送ってくれる関数
			// ゲームでチャットとか、プレイヤー名の入力とかの文字列入力に使える
			//神様かな？？
			TranslateMessage(&msg);
			// ウィンドウプロシージャにメッセージを送る
			DispatchMessage(&msg);

			// 「WM_QUIT」メッセージを受け取ったらループを抜ける
			if (msg.message == WM_QUIT) {
				//終了時はこのコードが確実に実行される
				//だから、ここでやりたいことを書くと良い
				break;
			}
		}
		else
		{
			// 前回フレーム開始からの経過時間(デルタタイム)を計測する
			timer.BeginFrame();

			// 計測したデルタタイムをアキュムレータへ積み立てる
			// (1フレームにつき1回だけ呼ぶこと)
			timer.AccumulateFrameTime();

			//毎フレーム必ず1回だけ更新する（入力・サウンド・カメラ）
			game.FrameUpdate(timer.GetDeltaTimeSeconds());

			// アキュムレータに溜まっている時間分だけ、
			// 固定間隔(1/60秒)で物理・ロジック更新を行う
			// 溜まっている時間が足りなくなったらConsumeFixedStep()がfalseを返し、ループを抜ける
			while (timer.ConsumeFixedStep())
			{
				// 固定タイムステップでの更新(常に1/60秒分として扱う)
				// ゲーム処理実行
				game.FixedUpdate(timer.GetFixedDeltaTime());
			}

			// 描画は1フレームにつき1回、実際に経過したデルタタイムを渡して行う
			game.Draw(timer.GetDeltaTimeSeconds());

			// 目標フレームレート(60FPS)になるよう、余った時間分だけ待機する
			timer.EndFrame();

		}
	}

	//ゲームループを抜けた後、ゲーム全体の終了処理を行う（第10週-M1 ステップ0.5）
	//これが無いと、RootGameData・各シーン・Renderer（ImGui含む）のUninitが一度も呼ばれない
	//gameはこの関数のローカル変数なので、関数を抜けて消える前のここで呼ぶ
	game.Uninit();


}

//ウィンドウプロシージャ
LRESULT CALLBACK MainApplication::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {

	//ImGui側にまずメッセージを渡す
	//ImGuiのウィンドウ（今回のヘルプUI等）が入力を使った場合、trueが返ってくる
	if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam)) {
		//ImGuiが処理済みなら、ゲーム側の処理は行わずここで終了する
		return true;
	}

	switch (uMsg)
	{
	case WM_DESTROY:// ウィンドウ破棄のメッセージ
		PostQuitMessage(0);// 「WM_QUIT」メッセージを送る　→　アプリ終了
		break;

	case WM_CLOSE:  // 「x」ボタンが押されたら
	{
		/*int res = MessageBoxA(NULL, "終了しますか？", "確認", MB_OKCANCEL);
		if (res == IDOK) {
			DestroyWindow(hWnd);  // 「WM_DESTROY」メッセージを送る
		}*/
		DestroyWindow(hWnd);  // 「WM_DESTROY」メッセージを送る
	}
	break;

	case WM_KEYDOWN: //キー入力があったメッセージ
		if (LOWORD(wParam) == VK_ESCAPE)
		{ //入力されたキーがESCAPEなら
			DestroyWindow(hWnd);  // 「WM_DESTROY」メッセージを送る
		}
		break;

	default:
		// 受け取ったメッセージに対してデフォルトの処理を実行
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
		break;
	}

	return 0;
}