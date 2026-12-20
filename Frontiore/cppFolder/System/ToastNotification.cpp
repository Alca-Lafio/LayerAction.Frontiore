
#include "../../headerFolder/System/ToastNotification.h"
#include "../../headerFolder/System/constantFile.h" //SCREEN_WIDTH/SCREEN_HEIGHTを使うため
#include "imgui/imgui.h"
#include <deque>

namespace ToastNotification
{
	namespace
	{
		//1件分のトースト情報をまとめた構造体（外部には公開しない内部専用データ）
		struct ToastEntry
		{
			std::string message;         //表示する文言
			float remainingTime = 0.0f;  //残り表示時間（秒）。0以下なら非表示扱い
			ToastType type = ToastType::Success; //種別（色分けに使う）
		};

		//1件のトーストを表示し続ける時間（秒）
		constexpr float TOAST_DISPLAY_SECONDS = 3.0f;

		//成功トースト用（常に1件だけ持つ。新しいものが来たら上書きする＝上書き方式）
		ToastEntry g_successToast;

		//失敗トースト用のキュー（先頭の1件だけを画面に表示する＝キュー方式）
		std::deque<ToastEntry> g_failureQueue;

			//失敗トーストの上からの位置(y)の既定値
			constexpr float FAILURE_TOAST_TOP_OFFSET_DEFAULT = 10.0f;

			//第11週-M2：失敗トーストの上からの位置(y)。SetFailureTopOffset()で変えるまでは既定値のまま
			float g_failureTopOffset = FAILURE_TOAST_TOP_OFFSET_DEFAULT;

		//1件分のトーストウィンドウを描画する共通処理（成功・失敗どちらからも呼ぶ）
		//windowName：ImGui内部で使うウィンドウ識別名（重複禁止）
		//pos, pivot：ImGui::SetNextWindowPosにそのまま渡す位置指定
		//entry：表示する中身（参照。クリックされたらremainingTimeを0にして即座に消す）
		//textColor：文字色（成功=緑系／失敗=赤系）
		void DrawToastWindow(const char* windowName, ImVec2 pos, ImVec2 pivot, ToastEntry& entry, ImVec4 textColor)
		{
			//移動・リサイズ・タイトルバー・折りたたみを禁止した固定オーバーレイにする
			ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
				| ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse;

			//毎フレーム中身に合わせて大きさを決め直す（第10週-M1）
			//これが無いと、最初に表示したメッセージの長さで大きさが固定され、後から来た長いメッセージが切れる
			//（NoResizeは「ユーザーのマウス操作での変更」を禁止するもので、こちらとは衝突しない）
			flags |= ImGuiWindowFlags_AlwaysAutoResize;

			ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
			ImGui::Begin(windowName, nullptr, flags);

			//このウィンドウ内の文字を拡大する（Begin()の直後に呼ぶ必要がある）
			ImGui::SetWindowFontScale(TOAST_FONT_SCALE);

			//文字色を変えてからメッセージを表示し、色を元に戻す
			ImGui::PushStyleColor(ImGuiCol_Text, textColor);

			//折り返したい幅（ピクセル）。画面幅に対する割合で決める
			const float wrapWidth = static_cast<float>(SCREEN_WIDTH) * TOAST_WRAP_WIDTH_RATIO;
			//PushTextWrapPos()には「ウィンドウ左端からの横位置」を渡すため、
			//今の書き出し位置（ウィンドウ内側の余白の分だけ右にずれている）に幅を足す
			const float wrapPosX = ImGui::GetCursorPosX() + wrapWidth;
			//ここから先の文字表示を、この横位置で折り返すようにする
			//（TextWrapped()は自動サイズ調整と互いを参照し合って1文字ずつ折り返されることがあるため使わない）
			ImGui::PushTextWrapPos(wrapPosX);

			ImGui::TextUnformatted(entry.message.c_str());

			//折り返し位置の指定を元に戻す（PushTextWrapPosと対にする）
			ImGui::PopTextWrapPos();

			ImGui::PopStyleColor();

			//このウィンドウの上でクリックされたら、即座に消す（残り時間を0にする）
			if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			{
				entry.remainingTime = 0.0f;
			}

			//フォント倍率を元に戻す
			//（毎フレーム設定し直しているので戻さなくても動くが、sceneEditorのガイド画面と同じく
			//　「変えたものは同じ関数の中で戻す」作法に揃える）
			ImGui::SetWindowFontScale(1.0f);

			ImGui::End();
		}
	}

	void ShowSuccess(const std::string& message)
	{
		//既存の内容を、新しい内容で丸ごと上書きする（残り時間も満タンにリセット）
		g_successToast.message = message;
		g_successToast.remainingTime = TOAST_DISPLAY_SECONDS;
		g_successToast.type = ToastType::Success;
	}

	void ShowFailure(const std::string& message)
	{
		//新しいエントリを作り、キューの末尾に積む（表示中でも消さず、順番待ちにする）
		ToastEntry entry;
		entry.message = message;
		entry.remainingTime = TOAST_DISPLAY_SECONDS;
		entry.type = ToastType::Failure;

		g_failureQueue.push_back(entry);
	}

	void Update(float dt)
	{
		//成功トーストの残り時間を減らす（0未満に沈み込まないようクランプする）
		if (g_successToast.remainingTime > 0.0f)
		{
			g_successToast.remainingTime -= dt;
			if (g_successToast.remainingTime < 0.0f)
			{
				g_successToast.remainingTime = 0.0f;
			}
		}

		//失敗トーストは、先頭の1件だけ時間を減らす
		if (!g_failureQueue.empty())
		{
			ToastEntry& front = g_failureQueue.front();
			front.remainingTime -= dt;

			//表示時間が切れたら先頭を取り除き、次のフレームからは次の1件が対象になる
			if (front.remainingTime <= 0.0f)
			{
				g_failureQueue.pop_front();
			}
		}
	}

	void Draw()
	{
		//成功トースト（画面左下。常時ヘルプUIと同じ基準点を使う。重なりはクリック消去で許容する運用）
		if (g_successToast.remainingTime > 0.0f)
		{
			ImVec2 pivot(0.0f, 1.0f); //左下基準
			ImVec2 pos(10.0f, static_cast<float>(SCREEN_HEIGHT) - 10.0f);
			ImVec4 greenColor(0.4f, 0.9f, 0.4f, 1.0f); //緑系

			DrawToastWindow("SuccessToast", pos, pivot, g_successToast, greenColor);
		}

		//失敗トースト（画面上部中央）。キューの先頭だけを描画する
		if (!g_failureQueue.empty())
		{
			ImVec2 pivot(0.5f, 0.0f); //横方向だけ中央基準
			ImVec2 pos(static_cast<float>(SCREEN_WIDTH) * 0.5f, g_failureTopOffset);
			ImVec4 redColor(1.0f, 0.4f, 0.4f, 1.0f); //赤系

			DrawToastWindow("FailureToast", pos, pivot, g_failureQueue.front(), redColor);
		}
	}

	void SetFailureTopOffset(float y)
	{
		g_failureTopOffset = y;
	}

	void ResetFailureTopOffset()
	{
		g_failureTopOffset = FAILURE_TOAST_TOP_OFFSET_DEFAULT;
	}
}
