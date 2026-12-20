#pragma once
#include <vector>
#include <string>
#include <d2d1.h>
#include "TextBlock.h"

class UiRenderer;

class DialogueView
{
public:
	DialogueView() = default;
	~DialogueView() = default;

	void SetRectsPx(const D2D1_RECT_F& outerRect,
		const D2D1_RECT_F& nameRect,
		const D2D1_RECT_F& bodyRect);

	void SetSpeakerNameUtf8(const std::string& utf8Name);
	void SetBodyUtf8(const std::string& utf8Body);

	void SetAutoMode(bool enable);
	bool IsAutoMode() const { return m_autoMode; }

	void SetAutoAdvanceSeconds(float sec);
	void Next();
	void ResetPage();

	void Draw(UiRenderer& renderer);
	void Update(float dt);

	void SetTypewriterEnabled(bool enable);
	void SetCharsPerSecond(float charsPerSecond);
	void SkipTypewriter();
	bool IsTypewriterFinished() const;

	bool HasDialogue() const;
	bool CanNext() const;
	bool IsLastPage() const;
	size_t GetPageCount() const;
	size_t GetCurrentPageIndex() const;

	void SetNextMarkEnabled(bool enable);

	void SetNextMarkBlinkEnabled(bool enable);
	void SetNextMarkBlinkInterval(float seconds);

	bool IsFinished() const;
	void Close();
	void ClearFinished();

	void SetVisible(bool visible);
	bool IsVisible() const;

private:
	void RebuildPages(UiRenderer* renderer = nullptr);

	std::wstring NormalizeBodyTextToUtf16(const std::string& utf8Body) const;

	void SplitAuthorBlocks(const std::wstring& normalized, std::vector<std::wstring>& outBlocks) const;
	void AutoSplitBlock(const std::wstring& blockUtf16, UiRenderer& renderer, std::vector<std::wstring>& outPages);
	size_t FindBestFitLength(const std::wstring& utf16, UiRenderer& renderer) const;
	size_t FindPreferredBreak(const std::wstring& utf16, size_t fitLen) const;

	void RefreshVisibleBodyText();

private:
	D2D1_RECT_F m_outerRectPx = D2D1::RectF(20.0f, 20.0f, 1580.0f, 200.0f);
	D2D1_RECT_F m_nameRectPx = D2D1::RectF(40.0f, 35.0f, 420.0f, 80.0f);
	D2D1_RECT_F m_bodyRectPx = D2D1::RectF(40.0f, 85.0f, 1560.0f, 180.0f);

	std::string m_speakerUtf8;
	std::string m_bodyUtf8;

	std::vector<std::wstring> m_pages16;
	size_t m_pageIndex = 0;

	bool  m_autoMode = false;
	float m_autoAdvanceSeconds = 2.5f;
	float m_autoTimer = 0.0f;

	ui::text::TextBlock m_nameBlock{};
	ui::text::TextBlock m_bodyBlock{};

	bool m_pagesDirty = true;
	bool m_needsAutoSplit = true;
	bool m_rectsInitialized = false;

	bool  m_typewriterEnabled = true;
	float m_charsPerSecond = 30.0f;
	float m_typewriterAccumulator = 0.0f;
	size_t m_visibleCharCount = 0;

	bool m_nextMarkEnabled = true;
	ui::text::TextBlock m_nextMarkBlock{};

	bool  m_nextMarkBlinkEnabled = true;
	float m_nextMarkBlinkInterval = 0.4f;
	float m_nextMarkBlinkTimer = 0.0f;
	bool  m_nextMarkVisible = true;

	bool m_finished = false;

	bool m_visible = false;
};