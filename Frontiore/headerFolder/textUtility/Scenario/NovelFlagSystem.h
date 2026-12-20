#pragma once
#include <string>
#include <unordered_map>

//====================================================
// ノベル用フラグ管理
//====================================================

class NovelFlagSystem
{
public:
	NovelFlagSystem() = default;
	~NovelFlagSystem() = default;

public:
	// フラグ設定
	void SetFlag(
		const std::string& name,
		bool value);

	// フラグ取得
	bool GetFlag(
		const std::string& name) const;

	// 全削除
	void Clear();

	//【St6】全部のフラグ（セーブに書き出す・章の始めの状態を覚えるため。読むだけ）
	const std::unordered_map<std::string, bool>& GetAll() const { return m_flags; }

	//【St6】全部を入れ替える（セーブから読んだ時・やめた章のフラグを戻す時）
	void SetAll(const std::unordered_map<std::string, bool>& flags) { m_flags = flags; }

private:
	// フラグ一覧
	std::unordered_map<std::string, bool> m_flags;
};