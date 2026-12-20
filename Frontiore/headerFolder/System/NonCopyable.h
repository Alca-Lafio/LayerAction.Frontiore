#pragma once

/*
コピーを禁止するためのクラス
このクラスは、派生クラスのコピーと代入を防ぐために設計されています。
コピーコンストラクタとコピー代入演算子を削除しています。
 */
class NonCopyable {
public:

	//デフォルトコンストラクタ
	NonCopyable() = default;

	//コピーコンストラクタを削除
	//Mainと言ってるだけとはいえ、これは一つだけ存在していなければいけない
	//１以外は許されないため、コピーは許可されず、削除する
	NonCopyable(const NonCopyable&) = delete;

	//コピー代入演算子を削除
	//同上故に、削除されていなければならない
	NonCopyable& operator=(const NonCopyable&) = delete;


};
