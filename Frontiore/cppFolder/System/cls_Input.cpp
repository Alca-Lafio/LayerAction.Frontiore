#include "../../headerFolder/System/cls_Input.h"
#include <windowsx.h>

#include "../../headerFolder/System/Renderer.h" //スクリーンサイズを取得するためだけのインクルード

cls_Input::cls_Input() {
	ZeroMemory(mouseState, sizeof(mouseState));
	ZeroMemory(mouseStateOld, sizeof(mouseStateOld));
	mousePos = { 0,0 };
	mouseMove = { 0,0 };
	hWnd = nullptr;
	VibrationTime = 0;
}

cls_Input::~cls_Input() {
	//振動を終了させる
	XINPUT_VIBRATION vibration;
	ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
	vibration.wLeftMotorSpeed = 0;
	vibration.wRightMotorSpeed = 0;
	XInputSetState(0, &vibration);
}

void cls_Input::RegisterRawInput(HWND hwnd) {
	hWnd = hwnd;

	RAWINPUTDEVICE rid = {};
	rid.usUsagePage = 0x01;
	rid.usUsage = 0x02; // Mouse
	rid.dwFlags = RIDEV_INPUTSINK;
	rid.hwndTarget = hWnd;


	RegisterRawInputDevices(&rid, 1, sizeof(rid));
}

void cls_Input::Update()
{
	//第11週-M2：見張り役用のカウンタ。Update()が呼ばれるたびに必ず1増える
	m_updateCount++;

	//1フレーム前の入力を記録しておく
	//フォーカスの有無に関わらず、常に「1つ前の状態」を保存しておく必要があるため、ここは無条件で毎回実行する
	for (int i = 0; i < 256; i++) { keyState_old[i] = keyState[i]; }
	controllerState_old = controllerState;

	// 自ウィンドウが現在フォーカスされているかどうかを判定する
	// GetForegroundWindow()は「今OS全体でアクティブになっているウィンドウのハンドル」を返すので、
	// それが自分のhWndと一致していなければ、非アクティブ状態だと分かる
	bool isFocused = (GetForegroundWindow() == hWnd);

	//第11週-M2：フォーカス状態をメンバへ保存する（1つ前の状態→今の状態の順で更新する）
	m_wasFocused = m_isFocused;
	m_isFocused = isFocused;

	//キー入力を更新
	//フォーカスが外れている間は取得処理自体を行わないことで、keyStateが前フレームの値のまま維持される
	//（GetKeyboardStateはOS全体のキー状態を見てしまうため、非アクティブ時に呼ぶと誤入力の原因になる）
	if (isFocused) {
		BOOL hr = GetKeyboardState(keyState);
	}

	//コントローラー入力を更新(XInput)
	//コントローラーはウィンドウフォーカスとは独立したデバイスのため、今回のガード対象外（今まで通り毎回更新）
	XInputGetState(0, &controllerState);

	//振動継続時間をカウント
	if (VibrationTime > 0) {
		VibrationTime--;
		if (VibrationTime == 0) { //振動継続時間が経った時に振動を止める
			XINPUT_VIBRATION vibration;
			ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
			vibration.wLeftMotorSpeed = 0;
			vibration.wRightMotorSpeed = 0;
			XInputSetState(0, &vibration);
		}
	}

	// 前フレームボタン保存
	//これもキー入力同様、フォーカスの有無に関わらず常に保存しておく必要があるため無条件で実行する
	for (int i = 0;i < 3;i++) mouseStateOld[i] = mouseState[i];

	// ボタン状態
	//フォーカスが外れている間は取得処理自体を行わないことで、mouseStateが前フレームの値のまま維持される
	//（GetAsyncKeyStateもOS全体のボタン状態を見てしまうため、キー入力と同じ理由でガードする）
	if (isFocused) {
		mouseState[0] = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
		mouseState[1] = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 1 : 0;
		mouseState[2] = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 1 : 0;
	}

	//第11週-M2（作2）：フォーカスを取り戻した瞬間の抑止処理
	//前フレームはフォーカスが無く、今フレームはある＝フォーカスを戻すためのクリックの最中である可能性が高い
	//そのクリックがそのままエディタへの配置・削除として誤爆しないよう、ボタンが一度全部離されるまで抑止する
	if (!m_wasFocused && m_isFocused) {
		m_suppressMouseUntilRelease = true;
	}
	if (m_suppressMouseUntilRelease) {
		//抑止中は、実際のOS側のボタン状態に関わらず「押されていない」ことにする
		mouseState[0] = 0;
		mouseState[1] = 0;
		mouseState[2] = 0;

		//フォーカスを戻したクリックのボタンが、実際に全部離されたかを直接確認する
		//（mouseStateを0で上書きしてしまっているため、mouseStateでは判定できない）
		bool anyButtonPhysicallyDown =
			(GetAsyncKeyState(VK_LBUTTON) & 0x8000) ||
			(GetAsyncKeyState(VK_RBUTTON) & 0x8000) ||
			(GetAsyncKeyState(VK_MBUTTON) & 0x8000);

		if (!anyButtonPhysicallyDown) {
			m_suppressMouseUntilRelease = false;
		}
	}

	// 絶対座標取得
	//マウス座標の追跡はクリック判定そのものではなく実害が無いため、今回のガード対象外（今まで通り毎回更新）
	POINT prevPos = mousePos;
	GetCursorPos(&mousePos);
	ScreenToClient(hWnd, &mousePos);

	// 相対移動量
	//これも座標追跡の一部なので、今回のガード対象外（今まで通り毎回更新）
	mouseMove.x = mousePos.x - prevPos.x;
	mouseMove.y = mousePos.y - prevPos.y;

	//【AL-3】左スティックの4方向の「押されている扱い」を決める（KeyIDの上下左右が使うので、押した瞬間を求めるより先）
	UpdateStickHeld();

	//【AL-3】KeyIDごとに押した瞬間・離した瞬間を求めて、固定ステップが使うまで覚える
	UpdateKeyIDEdges();

	//【第17週-M2-2】生のキー・マウスのボタンの押した瞬間も、固定ステップが使うまで覚える
	UpdateRawTriggerEdges();
}

//【第17週-M2-2】生のキー・マウスのボタンについて、押した瞬間を求めて覚える
//★足すだけ（falseにはしない）★（固定ステップが0回のフレームでも、次のフレームまで覚えておくため。消すのは ConsumeFixedStepEdges()）
void cls_Input::UpdateRawTriggerEdges(void) {
	//キー：前は押されていなくて、今は押されている（判定の式は GetKeyTrigger() と同じ）
	for (int i = 0; i < 256; ++i) {
		if ((keyState[i] & 0x80) && !(keyState_old[i] & 0x80)) {
			m_pendingRawKeyTrigger[i] = true;
		}
	}

	//マウスのボタン：同じ考え方（判定の式は GetMouseTrigger() と同じ）
	for (int i = 0; i < 3; ++i) {
		if (mouseState[i] != 0 && mouseStateOld[i] == 0) {
			m_pendingRawMouseTrigger[i] = true;
		}
	}
}

//【第17週-M2-2】固定ステップ用の「押した瞬間」（生のキー）。範囲外は押されていない扱い
bool cls_Input::GetKeyTriggerInFixedStep(int key) const {
	if (key < 0 || key >= 256) {
		return false;
	}
	return m_pendingRawKeyTrigger[key];
}

//【第17週-M2-2】固定ステップ用の「押した瞬間」（マウスのボタン。0：左、1：右、2：中）。範囲外は押されていない扱い
bool cls_Input::GetMouseTriggerInFixedStep(int button) const {
	if (button < 0 || button >= 3) {
		return false;
	}
	return m_pendingRawMouseTrigger[button];
}

//【AL-3】左スティックの4方向の「押されている扱い」を、しきい値2つで更新する（ヒステリシス）
void cls_Input::UpdateStickHeld(void) {
	//左スティックの値（-1〜1。XInputは右が+、上が+）
	const Vector2 stick = GetLeftAnalogStick();

	//向きごとの「その向きへ倒している量」（反対側へ倒している時は負になるので、しきい値に届かない）
	std::array<float, StickDir_Count> amount{};
	amount[StickDir_Up] = stick.y;
	amount[StickDir_Down] = -stick.y;
	amount[StickDir_Left] = -stick.x;
	amount[StickDir_Right] = stick.x;

	for (int dir = 0; dir < StickDir_Count; ++dir) {
		if (!m_stickHeld[dir]) {
			//押されていない扱いの向きは、「押した判定」以上で押されている扱いへ
			if (amount[dir] >= STICK_PRESS_THRESHOLD) {
				m_stickHeld[dir] = true;
			}
		}
		else {
			//押されている扱いの向きは、「離した判定」未満で押されていない扱いへ
			//（境目の0.3〜0.5で値が揺れても、押されている扱いのまま＝押した瞬間は1回しか起きない）
			if (amount[dir] < STICK_RELEASE_THRESHOLD) {
				m_stickHeld[dir] = false;
			}
		}
	}
}

//【AL-3】全てのKeyIDについて、押した瞬間・離した瞬間を求めて覚える
void cls_Input::UpdateKeyIDEdges(void) {
	//入力ガード（ImGuiが入力を使っているか）は、押した瞬間を覚える「この時点」の値で見る
	const bool isKeyboardBlocked = IsGameInputBlockedByUI(UIInputDevice::Keyboard);
	const bool isMouseBlocked = IsGameInputBlockedByUI(UIInputDevice::Mouse);

	for (int i = 0; i < LastKeyID; ++i) {
		const KeyID keyID = static_cast<KeyID>(i);

		//今の値（ガード無しの生の値）を、入力の種類ごとに求める
		const KeyIDDownParts parts = GetKeyIDDownRaw(keyID);
		const bool isDown = parts.Any();
		const bool wasDown = m_keyIDDownOld[i];

		//押した瞬間：前は押されていなくて、今は押されている
		if (isDown && !wasDown) {
			//入力ガード：ガードされていない種類の入力で押されている時だけ覚える
			//（キーボードだけで押していて、キーボードがガード中なら捨てる。コントローラーは止めない）
			const bool isAllowed =
				parts.controller ||
				(parts.keyboard && !isKeyboardBlocked) ||
				(parts.mouse && !isMouseBlocked);
			if (isAllowed) {
				m_pendingTrigger[i] = true; //既にtrueなら、そのまま
			}
		}

		//離した瞬間：前は押されていて、今は押されていない（ガードしない。止めるとジャンプの押しっぱなしが残るため）
		if (!isDown && wasDown) {
			m_pendingRelease[i] = true; //既にtrueなら、そのまま
		}

		//前の値を今の値で更新する
		m_keyIDDownOld[i] = isDown;
	}
}

//【AL-3】覚えている押した瞬間・離した瞬間を全て消す（固定ステップの終わりに呼ぶ）
void cls_Input::ConsumeFixedStepEdges(void) {
	m_pendingTrigger.fill(false);
	m_pendingRelease.fill(false);

	//【第17週-M2-2】生のキー・マウスのボタンの押した瞬間も、同じ時に消す
	m_pendingRawKeyTrigger.fill(false);
	m_pendingRawMouseTrigger.fill(false);
}

//【AL-3】覚えている値を消し、「前の値」を今の値に合わせる（インゲームに入る時に呼ぶ）
void cls_Input::ResetKeyIDEdges(void) {
	ConsumeFixedStepEdges();

	//今押されているキーは「前から押されていた」ことにする（入った瞬間に押した瞬間が出ない）
	for (int i = 0; i < LastKeyID; ++i) {
		m_keyIDDownOld[i] = GetKeyIDDownRaw(static_cast<KeyID>(i)).Any();
	}
}

//【AL-3】KeyIDの割り当て（仕様書2-1の表）を、ガード無しで、入力の種類ごとに求める
cls_Input::KeyIDDownParts cls_Input::GetKeyIDDownRaw(KeyID keyID) {
	KeyIDDownParts parts;

	switch (keyID)
	{
	case Key_Up:
		//キーボード：↑・W／コントローラー：十字キー上・左スティック上
		parts.keyboard = GetKeyPress(VK_UP) || GetKeyPress(VK_W);
		parts.controller = GetButtonPress(XINPUT_UP) || m_stickHeld[StickDir_Up];
		break;
	case Key_Down:
		//キーボード：↓・S／コントローラー：十字キー下・左スティック下
		parts.keyboard = GetKeyPress(VK_DOWN) || GetKeyPress(VK_S);
		parts.controller = GetButtonPress(XINPUT_DOWN) || m_stickHeld[StickDir_Down];
		break;
	case Key_Right:
		//キーボード：→・D／コントローラー：十字キー右・左スティック右
		parts.keyboard = GetKeyPress(VK_RIGHT) || GetKeyPress(VK_D);
		parts.controller = GetButtonPress(XINPUT_RIGHT) || m_stickHeld[StickDir_Right];
		break;
	case Key_Left:
		//キーボード：←・A／コントローラー：十字キー左・左スティック左
		parts.keyboard = GetKeyPress(VK_LEFT) || GetKeyPress(VK_A);
		parts.controller = GetButtonPress(XINPUT_LEFT) || m_stickHeld[StickDir_Left];
		break;
	case Key_Jump:
		//キーボード：Space／コントローラー：A
		parts.keyboard = GetKeyPress(VK_SPACE);
		parts.controller = GetButtonPress(XINPUT_A);
		break;
	case Key_NormalAttack:
		//キーボード：Z／マウス：左クリック（確認しやすいように）／コントローラー：X
		parts.keyboard = GetKeyPress(VK_Z);
		parts.mouse = GetMousePress(MOUSE_LEFT);
		parts.controller = GetButtonPress(XINPUT_X);
		break;
	case Key_Smash:
		//キーボード：X／コントローラー：Y
		parts.keyboard = GetKeyPress(VK_X);
		parts.controller = GetButtonPress(XINPUT_Y);
		break;
	case Key_Slide:
		//キーボード：C／コントローラー：B
		parts.keyboard = GetKeyPress(VK_C);
		parts.controller = GetButtonPress(XINPUT_B);
		break;
	case Key_Ougi:
		//キーボード：V／コントローラー：RB
		parts.keyboard = GetKeyPress(VK_V);
		parts.controller = GetButtonPress(XINPUT_RIGHT_SHOULDER);
		break;
	case LastKeyID:
	default:
		//番兵・範囲外は何も押されていない扱い
		break;
	}

	return parts;
}

Vector2  cls_Input::GetMousePos() const {
	Vector2 sup_mousePos = {};;
	sup_mousePos.x = static_cast<float>(mousePos.x);
	sup_mousePos.y = static_cast<float>(mousePos.y);
	return sup_mousePos;
	//return mousePos;
}

Vector2  cls_Input::GetMouseMove() const {
	Vector2 sup_mouseMove = {};;
	sup_mouseMove.x = static_cast<float>(mouseMove.x);
	sup_mouseMove.y = static_cast<float>(mouseMove.y);
	return sup_mouseMove;
	//return mouseMove;
}

//・マウスの当たり判定(四角)
//最後は中央原点かどうか
bool cls_Input::GetMouseHit_Square(const Vector3& pos, const Vector3& size, const bool Center) {

	//サイズは半分にする必要あり
	Vector3 sup_size = size / 2.0f;

	//四つ角の内、対角線上の二つをとる
	objPos op{};
	op.start = (pos - sup_size);
	op.end = (pos + sup_size);

	Vector2 mousePos = GetMousePos();

	//中央原点の場合は、ここで位置を変換しておく必要がある
	if (Center) {
		mousePos = UpleftToCenter(mousePos);
	}

	//startの方が値は小さく、endの方が値が大きい
	//なので、startが左下、endが右上。
	//まず、x座標内かを確認
	if (op.start.x <= mousePos.x && mousePos.x <= op.end.x) {
		//更に、y座標内部に居るかを確認
		if (op.start.y <= mousePos.y && mousePos.y <= op.end.y) {
			//ここが通るなら範囲内に居るものとする
			return true;
		}
	}

	return false;
}

//最後は中央原点かどうか
bool cls_Input::GetMouseHit_Square(const Vector3& pos, const Vector3& size, const Vector2& mPos, const bool Center) {

	//サイズは半分にする必要あり
	Vector3 sup_size = size / 2.0f;

	//四つ角の内、対角線上の二つをとる
	objPos op = {};
	op.start = (pos - sup_size);
	op.end = (pos + sup_size);

	Vector2 mousePos = mPos;

	//中央原点の場合は、ここで位置を変換しておく必要がある
	if (Center) {
		mousePos = UpleftToCenter(mousePos);
	}

	//startの方が値は小さく、endの方が値が大きい
	//なので、startが左下、endが右上。
	//まず、x座標内かを確認
	if (op.start.x <= mousePos.x && mousePos.x <= op.end.x) {
		//更に、y座標内部に居るかを確認
		if (op.start.y <= mousePos.y && mousePos.y <= op.end.y) {
			//ここが通るなら範囲内に居るものとする
			return true;
		}
	}

	return false;
}

bool cls_Input::GetMouseHit_Square(const objPos& pos, const bool Center) {

	Vector2 mousePos = GetMousePos();

	//中央原点の場合は、ここで位置を変換しておく必要がある
	if (Center) {
		mousePos = UpleftToCenter(mousePos);
	}

	//startの方が値は小さく、endの方が値が大きい
	//なので、startが左下、endが右上。
	//まず、x座標内かを確認
	if (pos.start.x <= mousePos.x && mousePos.x <= pos.end.x) {
		//更に、y座標内部に居るかを確認
		if (pos.start.y <= mousePos.y && mousePos.y <= pos.end.y) {
			//ここが通るなら範囲内に居るものとする
			return true;
		}
	}

	return false;
}

bool cls_Input::GetMouseHit_Square(const objPos& pos, const Vector2& mPos, const bool Center) {


	Vector2 mousePos = mPos;

	//中央原点の場合は、ここで位置を変換しておく必要がある
	if (Center) {
		mousePos = UpleftToCenter(mousePos);
	}

	//startの方が値は小さく、endの方が値が大きい
	//なので、startが左下、endが右上。
	//まず、x座標内かを確認
	if (pos.start.x <= mousePos.x && mousePos.x <= pos.end.x) {
		//更に、y座標内部に居るかを確認
		if (pos.start.y <= mousePos.y && mousePos.y <= pos.end.y) {
			//ここが通るなら範囲内に居るものとする
			return true;
		}
	}

	return false;
}

//マウスの当たり判定(四角)
bool cls_Input::GetMouseHit_Square(const cls_Object& obj) {
	Vector3 pos = obj.GetPos();
	Vector3 size = obj.GetSize();

	//後はもう上のヤツに投げればいい
	return GetMouseHit_Square(pos, size);
}

//マウスの当たり判定(四角)
bool cls_Input::GetMouseHit_Square(const cls_Object& obj, const Vector2& mousePos) {
	Vector3 pos = obj.GetPos();
	Vector3 size = obj.GetSize();

	//後はもう上のヤツに投げればいい
	return GetMouseHit_Square(pos, size, mousePos);
}

//----------------------------
// マウスボタン判定
//----------------------------
bool cls_Input::GetMousePress(const int& button) const {
	return mouseState[button] != 0;
}

bool cls_Input::GetMouseTrigger(const int& button) const {
	return mouseState[button] != 0 && mouseStateOld[button] == 0;
}

bool cls_Input::GetMouseRelease(const int& button) const {
	return mouseState[button] == 0 && mouseStateOld[button] != 0;
}

//キー入力
//プレス
bool cls_Input::GetKeyPress(const int& key) {
	return keyState[key] & 0x80;
}
//トリガー
bool cls_Input::GetKeyTrigger(const int& key) {
	return (keyState[key] & 0x80) && !(keyState_old[key] & 0x80);
}
//リリース
bool cls_Input::GetKeyRelease(const int& key) {
	return !(keyState[key] & 0x80) && (keyState_old[key] & 0x80);
}

//左アナログスティック
Vector2  cls_Input::GetLeftAnalogStick(void) {

	SHORT x = controllerState.Gamepad.sThumbLX; // -32768～32767
	SHORT y = controllerState.Gamepad.sThumbLY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1

	Vector2 sup_Left = {};
	DirectX::XMFLOAT2 Data = res;
	sup_Left.x = Data.x;
	sup_Left.y = Data.y;
	return sup_Left;
}
//右アナログスティック
Vector2  cls_Input::GetRightAnalogStick(void) {

	SHORT x = controllerState.Gamepad.sThumbRX; // -32768～32767
	SHORT y = controllerState.Gamepad.sThumbRY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1

	Vector2 sup_Right = {};
	DirectX::XMFLOAT2 Data = res;
	sup_Right.x = Data.x;
	sup_Right.y = Data.y;
	return sup_Right;
}

//左トリガー
float cls_Input::GetLeftTrigger(void) {
	BYTE t = controllerState.Gamepad.bLeftTrigger; // 0～255
	return t / 255.0f;
}
//右トリガー
float cls_Input::GetRightTrigger(void) {
	BYTE t = controllerState.Gamepad.bRightTrigger; // 0～255
	return t / 255.0f;
}

//ボタン入力
//プレス
bool cls_Input::GetButtonPress(const WORD& btn) {
	return (controllerState.Gamepad.wButtons & btn) != 0;
}
//トリガー
bool cls_Input::GetButtonTrigger(const WORD& btn) {
	return (controllerState.Gamepad.wButtons & btn) != 0 && (controllerState_old.Gamepad.wButtons & btn) == 0;
}
//リリース
bool cls_Input::GetButtonRelease(const WORD& btn) {
	return (controllerState.Gamepad.wButtons & btn) == 0 && (controllerState_old.Gamepad.wButtons & btn) != 0;
}

//振動
void cls_Input::SetVibration(int frame, float powor) {
	// XINPUT_VIBRATION構造体のインスタンスを作成
	XINPUT_VIBRATION vibration;
	ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));

	// モーターの強度を設定（0～65535）
	vibration.wLeftMotorSpeed = (WORD)(powor * 65535.0f);
	vibration.wRightMotorSpeed = (WORD)(powor * 65535.0f);
	XInputSetState(0, &vibration);

	//振動継続時間を代入
	VibrationTime = frame;
}

//コントローラとボタンの共用（押しっぱなし）
//【AL-3】割り当ては GetKeyIDDownRaw() へ切り出した。ここはガードをかけて「今の値」を返すだけ
bool cls_Input::GetInputPress(const KeyID& keyID)
{
	//範囲外（番兵を含む）は押されていない扱い
	if (keyID < 0 || keyID >= LastKeyID) {
		return false;
	}

	//【AL-1 Act17】ImGuiが入力を使っているかを、キーボード・マウスそれぞれ1回だけ求めておく
	//止めている間は、その種類の入力を読まない（コントローラーはそのまま）
	const bool isKeyboardBlocked = IsGameInputBlockedByUI(UIInputDevice::Keyboard);
	const bool isMouseBlocked = IsGameInputBlockedByUI(UIInputDevice::Mouse);

	//今の値を入力の種類ごとに求め、ガードされていない種類だけを見る
	const KeyIDDownParts parts = GetKeyIDDownRaw(keyID);
	return parts.controller ||
		(parts.keyboard && !isKeyboardBlocked) ||
		(parts.mouse && !isMouseBlocked);
}

//コントローラとボタンの共用（入力した瞬間）
//【AL-3】Update()で求めて覚えている値を返す（入力ガードは覚える時にかけ済み）
bool cls_Input::GetInputTrigger(const KeyID& keyID)
{
	//範囲外（番兵を含む）は押されていない扱い
	if (keyID < 0 || keyID >= LastKeyID) {
		return false;
	}
	return m_pendingTrigger[keyID];
}

//コントローラとボタンの共用（離した瞬間）
//【AL-3】Update()で求めて覚えている値を返す（離した瞬間はガードしない）
bool cls_Input::GetInputRelease(const KeyID& keyID)
{
	//範囲外（番兵を含む）は離されていない扱い
	if (keyID < 0 || keyID >= LastKeyID) {
		return false;
	}
	return m_pendingRelease[keyID];
}

//【AL-1 Act17】ImGuiが入力を使っているため、ゲームの入力を止めるべきかを返す
bool cls_Input::IsGameInputBlockedByUI(UIInputDevice device) const
{
	//ImGuiが初期化されていなければ、ImGui::GetIO()を呼べないので常にfalse
	if (!Renderer::IsImGuiInitialized()) {
		return false;
	}

	//ImGuiが毎フレーム教えてくれる「今、入力を使っているか」を見る
	const ImGuiIO& io = ImGui::GetIO();
	switch (device) {
	case UIInputDevice::Keyboard:
		//文字入力欄に打っている最中か（数値欄のCtrl+クリック直接入力・検索欄など）
		return io.WantTextInput;
	case UIInputDevice::Mouse:
		//マウスがImGuiの窓の上にある・ドラッグ中か
		return io.WantCaptureMouse;
	}
	return false;
}

