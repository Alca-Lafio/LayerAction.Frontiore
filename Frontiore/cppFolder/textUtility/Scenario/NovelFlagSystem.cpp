#include "../../../headerFolder/textUtility/Scenario/NovelFlagSystem.h"

//====================================================
// フラグ設定
//====================================================

void NovelFlagSystem::SetFlag(
	const std::string& name,
	bool value)
{
	m_flags[name] = value;
}

//====================================================
// フラグ取得
//====================================================

bool NovelFlagSystem::GetFlag(
	const std::string& name) const
{
	auto it = m_flags.find(name);

	// 無ければfalse
	if (it == m_flags.end()) {
		return false;
	}

	return it->second;
}

//====================================================
// 全削除
//====================================================

void NovelFlagSystem::Clear()
{
	m_flags.clear();
}