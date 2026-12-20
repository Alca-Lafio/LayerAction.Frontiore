#pragma once

enum class UiInputCommand : unsigned char
{
	None = 0,

	// 会話
	DialogueNext,
	DialogueSkipTypewriter,
	DialogueToggleAuto,

	// ログ
	LogScrollUp,
	LogScrollDown,
	LogJumpToEnd,

	//選択肢系
	ChoiceUp,
	ChoiceDown,
	ChoiceConfirm,
};