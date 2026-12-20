#pragma once
#include <cstdint> //uint8_t（PlayerVisualStateの型）を使うために必要

//【全アニメーション-1】プレイヤーの見た目の状態（段を持たない状態のアニメーションを引く鍵）
//★アクションの種類（PlayerActionKind）とは別に持つ★（攻撃・クールダウン・先行入力が使う列挙に、見た目だけの値を混ぜないため）
//※番号は保存しない（ファイルには名前で書く）ので、番号は明示しない
//※状態を足す時は、ここと AnimationData.h の ANIMATION_VISUAL_STATES・GetAnimationVisualStateKeyName() に1行ずつ足す
enum class PlayerVisualState : uint8_t
{
	None, //状態のアニメーションを描かない（今まで通りの立ち絵）
	Walk, //歩き：接地して横に進んでいる間
};
