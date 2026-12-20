#pragma once

#pragma comment(lib, "winmm.lib")

#include <cstdint>
#include <Windows.h>

//アプリケーションクラス
//初期化、終了処理、メインループを分離させたもの
class MainApplication
{
public:

	//デフォルトコンストラクタ
	MainApplication() = default;

	//コピーコンストラクタを削除
	//Mainと言ってるだけとはいえ、これは一つだけ存在していなければいけない
	//１以外は許されないため、コピーは許可されず、削除する
	MainApplication(const MainApplication&) = delete;

	//コピー代入演算子を削除
	//同上故に、削除されていなければならない
	MainApplication& operator=(const MainApplication&) = delete;

	//コンストラクタ
	//初期化処理を行う
	//ウィンドウサイズの横幅、縦幅を引数として渡す必要がある
	MainApplication(uint32_t width, uint32_t height);

	//デストラクタ
	//終了処理を行う
	~MainApplication();

	//実際にアプリケーションを実行する処理
	//メインループの箇所であり、メイン処理を担当する
	void RunApp();

	//ウィンドウの横幅を取得し、返す
	static uint32_t GetWidth() {
		return m_Width;
	}

	//ウィンドウの縦幅を取得して返す
	static uint32_t GetHeight() {
		return m_Height;
	}

	//ウィンドウハンドルを取得して返す
	static HWND GetWindow() {
		return m_hWnd;
	}

	//ウィンドウのインスタンスハンドルを取得して返す
	static HINSTANCE GetHInstance() {
		return m_hInst;
	}

private:
	static HINSTANCE m_hInst; //インスタンスハンドル
	static HWND m_hWnd; //ウィンドウハンドル
	static uint32_t m_Width; //ウィンドウの横幅
	static uint32_t m_Height; //ウィンドウの縦幅

	static bool InitApp(); //アプリの初期化
	static void UninitApp(); //アプリの終了
	static bool InitWindow(); //ウィンドウの初期化
	static void UninitWindow(); //ウィンドウの終了
	static void MainLoop(); //メインループ

	//ウィンドウプロシージャ関数
	//つまり、「ウィンドウ自体の操作」だと思われ
	//少なくとも、ゲームの終了をキー入力でやる場合はここになる、気がする
	static LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

};

