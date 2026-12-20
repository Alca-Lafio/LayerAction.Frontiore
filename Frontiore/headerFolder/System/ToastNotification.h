
#pragma once
#include <string>

// トースト通知（画面に一定時間だけ表示され、自動的に消える非モーダル通知）を
// どのシーンからでも呼び出せるようにするための、シーン非依存の管理機能
namespace ToastNotification
{
	//通知の種別（色分けに使う）
	enum class ToastType
	{
		Success, //成功（緑系で表示）
		Failure, //失敗（赤系で表示）
	};

	//セーブ成功などの「成功」トーストを表示する
	//既に表示中の成功トーストがあれば、内容・残り時間ごと即座に上書きする
	void ShowSuccess(const std::string& message);

	//セーブ失敗・ロード失敗などの「失敗」トーストをキューに積む
	//表示中の失敗トーストが残っている場合は、順番待ちとして積まれる
	void ShowFailure(const std::string& message);

	//毎フレーム呼び出す。残り表示時間の減算、キューの入れ替えを行う
	void Update(float dt);

	//毎フレーム呼び出す。ImGuiでトーストを描画する
	void Draw();

	//第11週-M2：失敗トーストの上からの位置(y)を変える
	//エディタの上のパレット（上のエリア）と重ならないよう、sceneEditorが滞在中だけ下げるために使う
	void SetFailureTopOffset(float y);

	//第11週-M2：失敗トーストの位置を既定値に戻す（エディタから離れるときに呼ぶ）
	void ResetFailureTopOffset();
}
