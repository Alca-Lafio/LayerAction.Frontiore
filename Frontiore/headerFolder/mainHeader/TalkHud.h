#pragma once
#include "TalkController.h" //会話の状態（オート・スキップ・バックログ）を読む

//【第21週-M6】会話の画面の案内（右上：オート・スキップの状態と操作）と、バックログの窓
//会話シーン（sceneItemTalk）と、ステージを止めて会話（StageTalkOverlay）の両方が使う
//（中身は sceneItemTalk::DrawTalkOverlay() にあった物をそのまま移した。見た目・動きは変わらない）
namespace TalkHud
{
	//描く（会話中でなければ何もしない）。backlogWasOpen：前のフレームでバックログを開いていたか（呼ぶ側が持つ）
	void Draw(const TalkController& talk, bool& backlogWasOpen);
}
