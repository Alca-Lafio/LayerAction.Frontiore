#pragma once
#include <Windows.h>
#include <cstdint>
//uint64_t（GetUpdateCount()の戻り値。第11週-M2）を使うために必要
#include <array>
//【AL-3】std::array（KeyIDごとの押した瞬間の保持）を使うために必要
#include "Vector.h"
#include "cls_Object.h"

#include <d3d11.h>  // DirectX11を使うためのヘッダーファイル
#include <DirectXMath.h> // DirextXの数学関連のヘッダーファイル

#include <Xinput.h> //XInputを使うためのヘッダーファイル
#pragma comment (lib, "xinput.lib") //XInputを使うために必要

//===== コントローラー用(WORD) =====
constexpr WORD XINPUT_A = 0x1000;
constexpr WORD XINPUT_B = 0x2000;
constexpr WORD XINPUT_X = 0x4000;
constexpr WORD XINPUT_Y = 0x8000;
constexpr WORD XINPUT_UP = 0x0001;
constexpr WORD XINPUT_DOWN = 0x0002;
constexpr WORD XINPUT_LEFT = 0x0004;
constexpr WORD XINPUT_RIGHT = 0x0008;
constexpr WORD XINPUT_START = 0x0010;
constexpr WORD XINPUT_BACK = 0x0020;
constexpr WORD XINPUT_LEFT_THUMB = 0x0040;   //左スティック押し込み
constexpr WORD XINPUT_RIGHT_THUMB = 0x0080;  //右スティック押し込み
constexpr WORD XINPUT_LEFT_SHOULDER = 0x0100;  //L
constexpr WORD XINPUT_RIGHT_SHOULDER = 0x0200; //R

//===== キーボード用(int) =====
//VK_0～9, VK_A～ZはASCII文字コードと同じ値(Windows.hには定義がないため、ここで独自定義)
constexpr int VK_0 = 0x30;
constexpr int VK_1 = 0x31;
constexpr int VK_2 = 0x32;
constexpr int VK_3 = 0x33;
constexpr int VK_4 = 0x34;
constexpr int VK_5 = 0x35;
constexpr int VK_6 = 0x36;
constexpr int VK_7 = 0x37;
constexpr int VK_8 = 0x38;
constexpr int VK_9 = 0x39;
constexpr int VK_A = 0x41;
constexpr int VK_B = 0x42;
constexpr int VK_C = 0x43;
constexpr int VK_D = 0x44;
constexpr int VK_E = 0x45;
constexpr int VK_F = 0x46;
constexpr int VK_G = 0x47;
constexpr int VK_H = 0x48;
constexpr int VK_I = 0x49;
constexpr int VK_J = 0x4A;
constexpr int VK_K = 0x4B;
constexpr int VK_L = 0x4C;
constexpr int VK_M = 0x4D;
constexpr int VK_N = 0x4E;
constexpr int VK_O = 0x4F;
constexpr int VK_P = 0x50;
constexpr int VK_Q = 0x51;
constexpr int VK_R = 0x52;
constexpr int VK_S = 0x53;
constexpr int VK_T = 0x54;
constexpr int VK_U = 0x55;
constexpr int VK_V = 0x56;
constexpr int VK_W = 0x57;
constexpr int VK_X = 0x58;
constexpr int VK_Y = 0x59;
constexpr int VK_Z = 0x5A;

//===== マウス用(int) =====
constexpr int MOUSE_LEFT = 0;
constexpr int MOUSE_RIGHT = 1;
constexpr int MOUSE_CENTER = 2;

//コントローラとキーボードの共用ID
//【AL-3】既存の6つは番号も含めて変えない。新しいキーは末尾（LastKeyIDの前）に足す
enum KeyID {
	Key_Up,
	Key_Down,
	Key_Right,
	Key_Left,
	Key_Jump,
	Key_NormalAttack,
	Key_Smash, //【AL-3】スマッシュ（X／コントローラーY。動作は10A1）
	Key_Slide, //【AL-3】スライド（C／コントローラーB。動作は11A2）
	Key_Ougi,  //【AL-3】必殺技（V／コントローラーRB。動作は13A2）
	LastKeyID, //番兵（キーの数）。std::array<bool, LastKeyID> のように、キーの数だけの配列を作る時に使う
};

//【AL-1 Act17】入力ガードで問い合わせる入力の種類
//コントローラーはImGuiと取り合わないので、ここには無い（止めない）
enum class UIInputDevice
{
	Keyboard, //キーボード（ImGuiが文字入力中なら止める）
	Mouse,    //マウス（ImGuiがマウスを使っているなら止める）
};

//元々のinputにマウス挙動を追加したもの
class cls_Input : public  NonCopyable {

	//この辺のマウス操作のコードはAI産です。マウスの取得方がわけわからんのじゃ
public:
	cls_Input();
	~cls_Input();

	// ウィンドウ作成後に一度だけ呼ぶ
	void RegisterRawInput(HWND hWnd);

	// 毎フレーム呼ぶ
	void Update();

	//第11週-M2：入力を読んだ回数（Update()の先頭で1増える）を返す
	//エディタ側の「見張り役」が、1フレームに0回〜N回呼ばれる不具合を検知するのに使う
	uint64_t GetUpdateCount() const { return m_updateCount; }

	//第11週-M2：今フォーカスがあるか（自ウィンドウがアクティブか）を返す
	bool IsFocused() const { return m_isFocused; }

	// マウス絶対座標（左上0,0）
	Vector2 GetMousePos() const;
	// マウス相対移動量（Raw Input準拠）
	Vector2 GetMouseMove() const;

	//マウスの当たり判定(四角のみ)
	bool GetMouseHit_Square(const Vector3& pos, const Vector3& size, const bool Center = true); //最後は中央原点かどうか
	bool GetMouseHit_Square(const Vector3& pos, const Vector3& size, const Vector2& mousePos, const bool Center = true); //最後は中央原点かどうか
	bool GetMouseHit_Square(const objPos& pos, const bool Center = true); //最後は中央原点かどうか
	bool GetMouseHit_Square(const objPos& pos, const Vector2& mousePos, const bool Center = true); //最後は中央原点かどうか
	bool GetMouseHit_Square(const cls_Object& obj);
	bool GetMouseHit_Square(const cls_Object& obj, const Vector2& mousePos);

	// ボタン
	bool GetMousePress(const int& button) const;
	bool GetMouseTrigger(const int& button) const;
	bool GetMouseRelease(const int& button) const;

	//以降はInputの取得、あるいはセットコード
	//キー入力
	bool GetKeyPress(const int& key);   //プレス(押している間ずっと)
	bool GetKeyTrigger(const int& key); //トリガー(押し始めた時)
	bool GetKeyRelease(const int& key); //リリース(押し終わった時)

	//【第17週-M2-2】固定ステップ用の「押した瞬間」（生のキー・マウスのボタン）
	//★使い分け★：Update()・FixedUpdate()（固定ステップから呼ばれる所）ではこちらを使う。FrameUpdate() では今まで通り GetKeyTrigger()・GetMouseTrigger()
	//（KeyIDと同じく、Update()で覚えて固定ステップ1回分だけ見える。1フレームに2回走っても2回目には見えず、0回なら次まで残る）
	//※ImGuiの入力中に止めるかは、呼ぶ側が決める（F7・F8のように止めないキーがあるため、ここでは止めない）
	bool GetKeyTriggerInFixedStep(int key) const;
	bool GetMouseTriggerInFixedStep(int button) const;

	//アナログスティック(コントローラー)
	Vector2 GetLeftAnalogStick(void);
	Vector2 GetRightAnalogStick(void);

	//トリガー(コントローラー)
	float GetLeftTrigger(void);
	float GetRightTrigger(void);

	//ボタン入力(コントローラー)
	bool GetButtonPress(const WORD& btn);   //プレス(押している間ずっと)
	bool GetButtonTrigger(const WORD& btn); //トリガー(押し始めた時)
	bool GetButtonRelease(const WORD& btn); //リリース(押し終わった時)

	//振動(コントローラー)
	//flame：振動を継続する時間(単位：フレーム)
	//powoe：振動の強さ(0～1)
	void SetVibration(int frame = 1, float powor = 1);

	//ボタン入力の取得（キーボードとコントローラ共有
	//【AL-1 Act17】Press・Triggerは、ImGuiが入力を使っている間、キーボード・マウスの部分を止める
	//（Releaseは止めない。止めるとジャンプの押しっぱなし状態が残ってしまうため）
	//【AL-3】Trigger・Releaseは「覚えている値」を返す形にした（Update()で求めて、固定ステップ1回分だけ覚える）
	//Pressは今まで通り「今の値」を返す
	bool GetInputPress(const KeyID& keyID);
	bool GetInputTrigger(const KeyID& keyID);
	bool GetInputRelease(const KeyID& keyID);

	//【AL-3】覚えている押した瞬間・離した瞬間を全て消す
	//sceneManager::FixedUpdate() でシーンの FixedUpdate() を呼んだ直後に呼ぶ
	//（1描画フレームに固定ステップが2回走っても、2回目には見えない。0回なら次の固定ステップまで残る）
	void ConsumeFixedStepEdges(void);

	//【AL-3】覚えている値を消し、「前の値」を今の値に合わせる
	//インゲームに入る時（sceneMainGame::SceneTrans()）に呼ぶ（前のシーンで押した分を持ち込まない）
	void ResetKeyIDEdges(void);

	//【AL-1 Act17】ImGui（パラメータ調整の窓など）が入力を使っているため、ゲームの入力を止めるべきかを返す
	//Keyboard：ImGuiが文字入力中か（ImGui::GetIO().WantTextInput）
	//Mouse   ：ImGuiがマウスを使っているか（ImGui::GetIO().WantCaptureMouse）
	//ImGuiが初期化されていなければ常にfalse
	//※この値は前の描画フレームのImGuiの状態から作られる（1フレーム遅れ）が、
	//　マウスを窓に乗せた時点でtrueになるので、クリックの瞬間には間に合う
	bool IsGameInputBlockedByUI(UIInputDevice device) const;


private:
	//【AL-3】1つのKeyIDが「今押されているか」を、入力の種類ごとに分けたもの
	//入力ガードはキーボード・マウスだけを止め、コントローラーは止めないため、まとめた1つのboolでは区別できない
	struct KeyIDDownParts
	{
		bool keyboard = false;   //キーボードの割り当てのどれかが押されているか
		bool mouse = false;      //マウスの割り当てのどれかが押されているか
		bool controller = false; //コントローラーの割り当て（十字キー・左スティックを含む）のどれかが押されているか

		//どれか1つでも押されているか（ガード無しの生の値）
		bool Any(void) const { return keyboard || mouse || controller; }
	};

	//【AL-3】KeyIDの割り当て（仕様書2-1の表）を、ガード無しで、入力の種類ごとに求める
	//GetInputPress() の中身（キーボード・マウス・コントローラーをまとめて見る部分）を切り出したもの
	KeyIDDownParts GetKeyIDDownRaw(KeyID keyID);

	//【AL-3】左スティックの4方向の「押されている扱い」を、しきい値2つで更新する（ヒステリシス。Update()の中で呼ぶ）
	void UpdateStickHeld(void);

	//【AL-3】全てのKeyIDについて、押した瞬間・離した瞬間を求めて覚える（Update()の最後で呼ぶ）
	void UpdateKeyIDEdges(void);

	//【第17週-M2-2】生のキー・マウスのボタンの押した瞬間を求めて覚える（Update()の最後で呼ぶ）
	void UpdateRawTriggerEdges(void);

	//【AL-3】左スティックの「押した判定」「離した判定」のしきい値（ActionTuningにしない。Act17に登録しない）
	//この値以上で「押されている」になり、離した判定の値未満になるまで「押されている」のまま
	static constexpr float STICK_PRESS_THRESHOLD = 0.5f;
	static constexpr float STICK_RELEASE_THRESHOLD = 0.3f;

	//【AL-3】左スティックの向き（m_stickHeld の添字）
	enum StickDir {
		StickDir_Up,
		StickDir_Down,
		StickDir_Left,
		StickDir_Right,
		StickDir_Count, //番兵（向きの数）
	};

	//【AL-3】左スティックの向きごとの「押されている扱い」（毎回の入力更新で決めて覚える）
	std::array<bool, StickDir_Count> m_stickHeld{};

	//【AL-3】KeyIDごとの「前の入力更新で押されていたか（ガード無しの生の値）」
	//今の値は UpdateKeyIDEdges() の中でその場で求め、比べた後にここへ入れる
	std::array<bool, LastKeyID> m_keyIDDownOld{};

	//【AL-3】KeyIDごとの「覚えている押した瞬間」「覚えている離した瞬間」
	//Update()で立て、ConsumeFixedStepEdges()で消す（固定ステップが1回使うまで覚えておく）
	std::array<bool, LastKeyID> m_pendingTrigger{};
	std::array<bool, LastKeyID> m_pendingRelease{};

	//【第17週-M2-2】生のキー（256個）・マウスのボタン（左・右・中）の「覚えている押した瞬間」
	//Update()で立て（足すだけ）、ConsumeFixedStepEdges()で消す（KeyIDと同じ）
	std::array<bool, 256> m_pendingRawKeyTrigger{};
	std::array<bool, 3> m_pendingRawMouseTrigger{};

	HWND hWnd;

	// マウス情報
	POINT mousePos;       // 絶対座標（左上0,0）
	POINT mouseMove;      // 相対移動量

	BYTE mouseState[3];       // 左・右・中ボタン
	BYTE mouseStateOld[3];    // 前フレーム

	//キー入力情報を保存する変数
	BYTE keyState[256] = {};
	BYTE keyState_old[256] = {};

	//コントローラー入力情報を保存する変数
	XINPUT_STATE controllerState = {};
	XINPUT_STATE controllerState_old = {};

	int VibrationTime; //振動継続時間をカウントする変数

	//第11週-M2：見張り役用。Update()が呼ばれるたびに1増える（1フレームに何回呼ばれたかを外から数えられるようにする）
	uint64_t m_updateCount = 0;

	//第11週-M2：フォーカス関連。今のフレーム・1つ前のフレームのフォーカス状態
	bool m_isFocused = false;
	bool m_wasFocused = false;

	//第11週-M2：フォーカスを取り戻した直後、実際のボタンがすべて離されるまでマウスのボタンを「押されていない」ことにする抑止フラグ
	//（フォーカスを戻すためのクリックが、そのままエディタへの配置クリックとして誤爆するのを防ぐ。作2）
	bool m_suppressMouseUntilRelease = false;
};

