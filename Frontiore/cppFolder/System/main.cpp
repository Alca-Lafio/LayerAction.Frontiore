
#include "../../headerFolder/System/main.h"
#include "../../headerFolder/System/MainApplication.h"

#include "../../headerFolder/System/constantFile.h"


// エントリーポイント
int main(void)
{
	//コンソールへの出力を、文字コード「UTF-8」で解釈させる設定
	//これが無いと、プロジェクト設定「/utf-8」で焼き込まれた日本語の文字列リテラルが、
	//コンソール側の既定の文字コード（Shift-JIS等）とズレて文字化けしてしまう
	//これを行う理由は、headerのファイル名の箇所に日本語を使いたいから
	SetConsoleOutputCP(CP_UTF8);

	// コンソールの「クイック編集モード」を無効化する
	// これが有効なままだと、コンソール画面内でマウスドラッグして文字を選択(コピー)している間、
	// そのコンソールへの書き込み(WriteConsoleW等)が止まってしまい、
	// 結果としてゲーム全体の処理が止まって見える(フリーズしたように見える)現象が起きる
	// これを防ぐため、起動直後にクイック編集モードのフラグだけを外しておく

	// 現在の標準入力(コンソール)のハンドルを取得する
	HANDLE hConsoleInput = GetStdHandle(STD_INPUT_HANDLE);

	// ハンドルが正常に取得できた場合のみ処理を行う(コンソールが無い環境等への安全策)
	if (hConsoleInput != INVALID_HANDLE_VALUE && hConsoleInput != nullptr)
	{
		// 現在のコンソールの入力モード(設定)を取得する
		DWORD consoleMode = 0;
		if (GetConsoleMode(hConsoleInput, &consoleMode))
		{
			// クイック編集モードのフラグ(ENABLE_QUICK_EDIT_MODE)だけを取り除く
			// ついでに、マウス操作自体は今まで通り可能にしておきたいので、ENABLE_EXTENDED_FLAGSは立てておく
			// (ENABLE_QUICK_EDIT_MODEを設定・解除する際は、ENABLE_EXTENDED_FLAGSを併せて立てる必要があるための対応)
			consoleMode &= ~ENABLE_QUICK_EDIT_MODE;
			consoleMode |= ENABLE_EXTENDED_FLAGS;

			// 変更した設定をコンソールへ反映する
			SetConsoleMode(hConsoleInput, consoleMode);
		}
	}


	//モードの分岐
	// デバッグモードでビルドしたとき(if)と、リリースモードでビルドしたとき(else)で実行される場所が変わる
#if defined(DEBUG) || defined(_DEBUG)
	//デバッグモード時の処理：メモリリーク（漏れ）の自動検出
	//これを呼ぶと「ゲームが終了した瞬間に、返し忘れているメモリがないか」をWindowsが自動で隅々までチェックしてくれる
	//もし返し忘れたメモリ（バグ）があれば、開発ツールの出力画面に「何バイトのメモリが残ったままだよ！」と警告を出して教えてくれます。
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#else
	//リリースモード（本番）時の処理：黒い画面/コンソールウィンドウを隠す

	// コンソールウィンドウのハンドルを取得
	HWND consoleWindow = GetConsoleWindow();
	// コンソールウィンドウを非表示にする
	ShowWindow(consoleWindow, SW_HIDE);
#endif//defined(DEBUG) || defined(_DEBUG)

	// アプリケーション実行
	MainApplication app(SCREEN_WIDTH, SCREEN_HEIGHT);
	app.RunApp();

	return 0;
}