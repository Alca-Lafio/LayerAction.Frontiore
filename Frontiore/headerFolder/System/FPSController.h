#pragma once
#include <chrono>
#include <thread>
#include <cstdint>
#include <stdexcept>

/*
ゲームループの始まりと終わりに関数を呼ぶだけで自動的にFPSを固定してくれるクラス

「Windowsだけでなく、MacでもSwitchでもスマホでも、C++が動く環境ならどこでもそのまま動く」

1つのクラスにカプセル化されているので使いやすい
旧式との違いは「どんな環境でも使い回せるように、洗練された洗練されたスマートなFPSコントローラー」らしいよ(by.AI(Gemini))

*/
class FPS {
public:
	FPS() = delete;

	//初期化
	//引数に渡されたフレームを維持しようとおもったら、１フレーム辺り何マイクロ秒使えるのかを計算し、現在の時間と共に記録する
	explicit FPS(uint64_t fps)
		: m_MicrosecondsPerFrame(1000000 / fps)
	{
		if (fps == 0) {
			throw std::invalid_argument("fps must not be zero");
		}

		auto now = std::chrono::steady_clock::now();

		m_frameStartTime = now;
		m_prevFrameStartTime = now;
	}

	//フレーム開始時に呼ぶ
	//前回のループの開始から今回のループの開始までに何マイクロ秒かかったか（デルタタイム）を計算して返す
	uint64_t BeginFrame() {
		auto now = std::chrono::steady_clock::now();

		auto delta_us =
			std::chrono::duration_cast<std::chrono::microseconds>(
				now - m_prevFrameStartTime
			).count();

		m_prevFrameStartTime = now;
		m_frameStartTime = now;

		// GetDeltaTimeSeconds()で秒単位に変換して使えるように、
		// 計測したマイクロ秒を後で参照できる場所に保存しておく
		m_LastDeltaMicroseconds = static_cast<uint64_t>(delta_us);

		return static_cast<uint64_t>(delta_us);
	}

	//フレーム終了時に呼ぶ
	//「今回の開始時間 + 1フレームあたりの時間」を計算する
	// もし処理が早く終わりすぎていたら、その時間になるまでプログラムをスリープ（待機）させて時間を引き延ばすことを行う
	void EndFrame() const {
		auto targetTime =
			m_frameStartTime +
			std::chrono::microseconds(m_MicrosecondsPerFrame);

		std::this_thread::sleep_until(targetTime);
	}

	// 直近のBeginFrame()で計測したデルタタイムを、秒単位(float)で取得する
// Game::Update() / Game::Draw()にdtとして渡す時はこちらを使う
	float GetDeltaTimeSeconds() const {
		// マイクロ秒 → 秒への変換(1秒 = 1,000,000マイクロ秒)
		return static_cast<float>(m_LastDeltaMicroseconds) / 1000000.0f;
	}

	// 固定タイムステップの間隔(1/60秒)を取得する
	// 固定更新でGame::Update()を呼ぶ時のdtとして渡す
	float GetFixedDeltaTime() const {
		return m_FixedDeltaTime;
	}

	// 直近のデルタタイム(秒)をアキュムレータに積み立てる
	// 使い方：毎フレーム、BeginFrame()の直後に1回だけ呼ぶこと
	void AccumulateFrameTime() {
		// 経過時間をアキュムレータに加算する
		m_Accumulator += GetDeltaTimeSeconds();

		// 1フレームで消化してよい時間の上限(固定間隔 × 最大消化回数)
		const float maxAccumulatable = m_FixedDeltaTime * MAX_FIXED_STEPS_PER_FRAME;

		// 上限を超えていたら、超過分は切り捨てる
		// (重い処理で止まった後、延々と追いつこうとする「スパイラル・オブ・デス」を防ぐため)
		if (m_Accumulator > maxAccumulatable) {
			m_Accumulator = maxAccumulatable;
		}
	}

	// 固定タイムステップを1回分消化できるか判定する
	// 使い方：while(timer.ConsumeFixedStep()) { game.Update(...); } のように、
	// trueが返る間はGame::Update()を呼び続ける
	bool ConsumeFixedStep() {
		// アキュムレータに固定間隔以上の時間が溜まっていれば、1回分を消化する
		if (m_Accumulator >= m_FixedDeltaTime) {
			m_Accumulator -= m_FixedDeltaTime;
			return true;
		}

		// 溜まっている時間が足りなければ、これ以上は消化しない
		return false;
	}

private:
	uint64_t m_MicrosecondsPerFrame = 0;

	//時間の差を計算するときに必要
	std::chrono::steady_clock::time_point m_frameStartTime;
	std::chrono::steady_clock::time_point m_prevFrameStartTime;

	// 固定タイムステップの間隔(秒) = 1/60秒
	// static constexprにより、コンパイル時に値が確定する定数となる
	// (C++20補足：static constexprなメンバはクラス内定義のみでODR的に問題なく使用可能)
	static constexpr float m_FixedDeltaTime = 1.0f / 60.0f;

	// 1フレームで固定更新を消化できる最大回数(5回)
	static constexpr int MAX_FIXED_STEPS_PER_FRAME = 5;

	// 固定更新の消化待ちとして溜まっている時間(秒)
	// BeginFrame()で得たデルタタイムをここに積み立てていく
	float m_Accumulator = 0.0f;

	// BeginFrame()で計測した直近のデルタタイム(マイクロ秒)
	// GetDeltaTimeSeconds()で秒単位に変換する際に使う
	uint64_t m_LastDeltaMicroseconds = 0;
};

/*
	//旧60FPS換算コード　ここから==============================================
	// どうやら、こっちはWindows限定の機能を使っているため、Windows以外だと動かない
	//生データの関係上、コードが取っ散らかりやすい
	//上との違いをAI(Gemini)君に出してもらったら、こっちは「Windowsで泥臭くタイマーを叩く準備」らしいよ

	//FPS計測用変数
	int fpsCounter = 0;
	long long oldTick = GetTickCount64();//前回計測時の時間
	long long nowTick = oldTick;//今回計測時の時間

	// FPS固定用変数
	LARGE_INTEGER liWork; //workがつく変数は作業用変数
	long long frequency; //どれくらい細かく時間をカウントできるか
	QueryPerformanceFrequency(&liWork);
	frequency = liWork.QuadPart;
	//時間（単位：カウント）取得
	QueryPerformanceCounter(&liWork);
	long long oldCount = liWork.QuadPart;//前回計測時の時間
	long long nowCount = oldCount;//今回計測時の時間

	// ゲームループ
	while (1)
	{
		// 新たにメッセージがあれば
		if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			// ウィンドウプロシージャにメッセージを送る
			DispatchMessage(&msg);

			// 「WM_QUIT」メッセージを受け取ったらループを抜ける
			if (msg.message == WM_QUIT) {
				//終了時はこのコードが確実に実行される
				break;
			}
		}
		else
		{
			QueryPerformanceCounter(&liWork);//現在時間を取得
			nowCount = liWork.QuadPart;

			// 60FPS用の目標カウント
			const LONGLONG stepCount = frequency / 60;

			//「1 / 60秒」が経過したか？
			if (nowCount >= oldCount + stepCount) {

				// 実際に経過した時間を dt(秒) にする
				LONGLONG elapsedCount = nowCount - oldCount;
				float dt = (float)elapsedCount / (float)frequency;

				// 次回判定用に更新
				oldCount = nowCount;

				// ゲーム処理実行
				game.Update(dt);
				game.Draw(dt);

				fpsCounter++; //ゲーム処理を実行したら＋１する
				oldCount = nowCount;
			}

			nowTick = GetTickCount64(); //現在時間を取得
			//前回計測から1000ミリ秒が経過したか？
			if (nowTick >= oldTick + 1000) {
				//FPS表示
				//char str[32];
				//wsprintfA(str, "FPS=%d", fpsCounter);
				//SetWindowTextA(hWnd, str);
				//FPSの表示　ウィンドウ名を書き換え
				//std::string suptxt = std::to_string(fpsCounter);
				//SetWindowTextA(hWnd, suptxt.c_str());
				// カウンターリセット
				fpsCounter = 0;
				oldTick = nowTick;
			}
		}
	}
	//旧60FPS換算コード　ここまで==============================================
*/