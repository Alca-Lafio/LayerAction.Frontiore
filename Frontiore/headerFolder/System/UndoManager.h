#pragma once

#include <vector>
#include <deque>
#include "ConsoleLogger.h" //ログ出力に使う

//第11週-M2：2つ目の型引数（マスの変化と一緒に記録するもの）の既定値
//中身を持たない空の構造体。ギミックの記録などを使わない呼び出し側は、この既定値のまま使える
struct UndoNoExtra {};

//第11週-M2：Undo/Redoの方向。確認・適用の関数へ「どちら向きの処理をしているか」を伝えるために使う
enum class UndoDirection {
	Undo,
	Redo,
};

//第11週-M2：Undo()/Redo()の戻り値。呼び出し側が3通りを区別できるようにする
enum class UndoResult {
	Done,    //実行できた
	Empty,   //履歴が空だった（そもそも戻す/進める操作が無い）
	Blocked, //確認関数がfalseを返したため中止した（履歴はそのまま残る＝何も変わっていない）
};

//T：マス1つ分の値の型（今回はint）
//TExtra：マスの変化と一緒に1つの操作として記録したいもの（今回はギミックの追加・削除の一覧）
//　　　　既定はUndoNoExtra（空）なので、ギミックを扱わない呼び出し側は今まで通り使える
template<typename T, typename TExtra = UndoNoExtra>
class UndoManager {
public:
	struct Diff {
		size_t index = 0;
		T oldValue = 0; //ここの型は同じ
		T nowValue = 0; //ここの型は同じ
	};

	struct Action {
		std::vector<Diff> diffs;
		TExtra extra = {};        //第11週-M2：この操作と一緒に記録する値
		bool isBulkClear = false;
	};

	//どうやら関数の内部もクラス定義の中に書く必要がある、らしい
	//すくなくともエラった

	//第11週-M2：2つ目の型の値も受け取れる形にした（既定値で呼べば、今までの呼び方と同じ意味になる）
	void RecordAction(const std::vector<Diff>& diffs, const TExtra& extra = TExtra{}, bool isBulkClear = false) {

		/*
		ブロッククリアの場合は、変化記録が無くても履歴を消しておく
		isBulkClear == trueの場合：
			undoQueue.clear(); redoQueue.clear(); で両方を空にする
		*/
		if (isBulkClear) {
			ResetHistory();
		}

		//diffsが空なら何もせず終了（変化が無かった操作は記録しない）
		if (diffs.empty())
			return;

		//これは共通
		Action nowAction = { .diffs = diffs, .extra = extra, .isBulkClear = isBulkClear };

		/*
		isBulkClear == trueの場合：
			新しいActionを組み立ててundoQueueに1件だけ積む
		*/
		if (isBulkClear) {
			undoQueue.push_back(nowAction);
		}

		/*
		isBulkClear == falseの場合：
			新しいActionを組み立ててundoQueueの末尾（push_back）に積む
			redoQueue.clear();（新規操作が起きたのでRedoは破棄）
			undoQueue.size() > MAX_HISTORYなら、undoQueue.pop_front();で最古の1件を捨てる
		*/

		else {
			undoQueue.push_back(nowAction);
			redoQueue.clear();
			//記録の最大数を超えていたら、一番古いものを消す
			if (MAX_HISTORY < undoQueue.size()) {
				undoQueue.pop_front();
			}
		}

	};

	//第11週-M2：確認(canApply)→適用(apply)の2段階でUndoを行う
	//canApply：(const TExtra&, UndoDirection) -> bool を満たす関数（またはラムダ）。
	//　　　　　falseを返したら「戻せない」とみなし、target/extraのどちらにも一切触れずBlockedを返す
	//apply：(const TExtra&, UndoDirection) -> void を満たす関数。マス以外の後片付け（ギミックのリスト等）を行う
	//C++20の補足：呼び出せる形を制限したい場合はrequires節も使えるが、今回は必須ではないので付けていない
	template <typename CanApplyFn, typename ApplyFn>
	UndoResult Undo(std::vector<T>& target, CanApplyFn canApply, ApplyFn apply) {

		//undoQueueが空ならEmptyを返して終了
		if (undoQueue.empty())
			return UndoResult::Empty;

		//末尾（＝直近のAction）を、まだ取り出さずに参照だけする
		//（確認が通らなかった場合に、キューへ触れずそのまま残すため）
		const Action& undoAction = undoQueue.back();

		//適用の前に、一緒に記録したものが戻せるかを確認する。戻せないなら何も変えずに中止する
		if (!canApply(undoAction.extra, UndoDirection::Undo)) {
			return UndoResult::Blocked;
		}

		//戻せると分かったので、ここでコピーを取ってから実際にキューを操作する
		Action appliedAction = undoAction;
		undoQueue.pop_back();

		//マスの変化を「記録の後ろから」変更前の値に戻す（不55：Undoは必ず後ろから。Redoと逆）
		for (auto it = appliedAction.diffs.rbegin(); it != appliedAction.diffs.rend(); ++it) {
			target[it->index] = it->oldValue;
		}

		//一緒に記録したものをUndo方向で適用する（ギミックのリストの書き戻し等）
		apply(appliedAction.extra, UndoDirection::Undo);

		//取り出したActionを、そのままredoQueueの末尾に積む
		redoQueue.push_back(appliedAction);

		ConsoleLogger::LogF("一手戻しました");

		return UndoResult::Done;
	};

	//第11週-M2：Undoとほぼ対称。redoQueueから取り出し、nowValueを書き込み、undoQueueに積み直す
	template <typename CanApplyFn, typename ApplyFn>
	UndoResult Redo(std::vector<T>& target, CanApplyFn canApply, ApplyFn apply) {

		//redoQueueが空ならEmptyを返して終了
		if (redoQueue.empty())
			return UndoResult::Empty;

		const Action& redoAction = redoQueue.back();

		if (!canApply(redoAction.extra, UndoDirection::Redo)) {
			return UndoResult::Blocked;
		}

		Action appliedAction = redoAction;
		redoQueue.pop_back();

		//マスの変化を「記録の先頭から」変更後の値にする（不55：Redoは必ず先頭から。Undoと逆）
		for (const auto& diff : appliedAction.diffs) {
			target[diff.index] = diff.nowValue;
		}

		apply(appliedAction.extra, UndoDirection::Redo);

		//取り出したActionを、そのままundoQueueの末尾に積む
		undoQueue.push_back(appliedAction);

		ConsoleLogger::LogF("一手取り消しました");

		return UndoResult::Done;
	};

	//undo/redoが出来るかどうか
	//ここで逆にしている理由は、undoQueue.empty()がtrueだと、undoが出来ない判定にしてほしいから
	bool CanUndo() { return !(undoQueue.empty()); };
	bool CanRedo() { return !(redoQueue.empty()); };

	//【第17週-M2-3】次に Undo（Redo）する操作を、変えずに見るだけ。空なら nullptr
	//★返したポインタは、次に Undo・Redo・記録を行うまでの間だけ使う★（deque の要素は、出し入れで場所が無効になることがあるため）
	const Action* PeekUndo() const { return undoQueue.empty() ? nullptr : &undoQueue.back(); }
	const Action* PeekRedo() const { return redoQueue.empty() ? nullptr : &redoQueue.back(); }

	//履歴を消す
	void ResetHistory() {
		undoQueue.clear();
		redoQueue.clear();

		ConsoleLogger::LogF("履歴を消去しました");
	};

	//第11週-M2：指定した値が、Undo・Redoどちらかの履歴の中（変更前・変更後のどちらか）に
	//1回でも登場していればtrue（枠の回収判定に使う。「戻せる可能性がある間は回収しない」ため）
	bool ContainsValue(const T& value) const {

		for (const Action& action : undoQueue) {
			for (const Diff& diff : action.diffs) {
				if (diff.oldValue == value || diff.nowValue == value) {
					return true;
				}
			}
		}
		for (const Action& action : redoQueue) {
			for (const Diff& diff : action.diffs) {
				if (diff.oldValue == value || diff.nowValue == value) {
					return true;
				}
			}
		}
		return false;
	}

private:
	//std::dequeの要素へのアクセスは先頭と末尾のみ
	//まぁ、undoredoで途中のを操作することって無いことだろうし
	std::deque<Action> undoQueue;
	std::deque<Action> redoQueue;
	static constexpr size_t MAX_HISTORY = 512;
};
