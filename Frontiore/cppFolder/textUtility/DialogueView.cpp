#include "../../headerFolder/textUtility/DialogueView.h"
#include "../../headerFolder/textUtility/UiRenderer.h"
#include "../../headerFolder/textUtility/UiFontId.h"
#include "../../headerFolder/textUtility/UtfConvert.h"

#include <algorithm>
#include "../../headerFolder/textUtility/UiSystem.h"

void DialogueView::SetRectsPx(const D2D1_RECT_F& outerRect,
	const D2D1_RECT_F& nameRect,
	const D2D1_RECT_F& bodyRect)
{
	const bool outerChanged =
		m_outerRectPx.left != outerRect.left ||
		m_outerRectPx.top != outerRect.top ||
		m_outerRectPx.right != outerRect.right ||
		m_outerRectPx.bottom != outerRect.bottom;

	const bool nameChanged =
		m_nameRectPx.left != nameRect.left ||
		m_nameRectPx.top != nameRect.top ||
		m_nameRectPx.right != nameRect.right ||
		m_nameRectPx.bottom != nameRect.bottom;

	const bool bodyChanged =
		m_bodyRectPx.left != bodyRect.left ||
		m_bodyRectPx.top != bodyRect.top ||
		m_bodyRectPx.right != bodyRect.right ||
		m_bodyRectPx.bottom != bodyRect.bottom;

	if (m_rectsInitialized && !outerChanged && !nameChanged && !bodyChanged) {
		return;
	}

	m_outerRectPx = outerRect;
	m_nameRectPx = nameRect;
	m_bodyRectPx = bodyRect;

	const float nameW = (std::max)(1.0f, m_nameRectPx.right - m_nameRectPx.left);
	const float nameH = (std::max)(1.0f, m_nameRectPx.bottom - m_nameRectPx.top);
	m_nameBlock.SetLayoutSizePx(nameW, nameH);
	m_nameBlock.InvalidateLayout();

	const float bodyW = (std::max)(1.0f, m_bodyRectPx.right - m_bodyRectPx.left);
	const float bodyH = (std::max)(1.0f, m_bodyRectPx.bottom - m_bodyRectPx.top);
	m_bodyBlock.SetLayoutSizePx(bodyW, bodyH);

	m_nextMarkBlock.SetFontId((unsigned char)UiFontId::Default);
	m_nextMarkBlock.SetLayoutSizePx(40.0f, 40.0f);
	m_nextMarkBlock.SetTextUtf8("▼");

	m_bodyBlock.InvalidateLayout();

	m_pagesDirty = true;
	m_needsAutoSplit = true;
	m_rectsInitialized = true;
}

void DialogueView::SetSpeakerNameUtf8(const std::string& utf8Name)
{
	m_speakerUtf8 = utf8Name;
	m_nameBlock.SetFontId((unsigned char)UiFontId::Name);
	m_nameBlock.SetTextUtf8(m_speakerUtf8);
}

std::wstring DialogueView::NormalizeBodyTextToUtf16(const std::string& utf8Body) const
{
	std::string s = utf8Body;

	// [br] -> \n
	for (;;) {
		const size_t pos = s.find("[br]");
		if (pos == std::string::npos) break;
		s.replace(pos, 4, "\n");
	}

	// [p] -> 空行
	for (;;) {
		const size_t pos = s.find("[p]");
		if (pos == std::string::npos) break;
		s.replace(pos, 3, "\n\n");
	}

	return ui::text::Utf8ToUtf16(s);
}

void DialogueView::SplitAuthorBlocks(const std::wstring& normalized, std::vector<std::wstring>& outBlocks) const
{
	outBlocks.clear();

	const std::wstring marker = L"[page]";

	size_t start = 0;
	while (start <= normalized.size()) {
		const size_t pos = normalized.find(marker, start);

		if (pos == std::wstring::npos) {
			std::wstring block = normalized.substr(start);
			if (!block.empty()) {
				outBlocks.emplace_back(std::move(block));
			}
			break;
		}

		std::wstring block = normalized.substr(start, pos - start);
		outBlocks.emplace_back(std::move(block));
		start = pos + marker.size();
	}

	if (outBlocks.empty()) {
		outBlocks.emplace_back(L"");
	}
}

size_t DialogueView::FindPreferredBreak(const std::wstring& utf16, size_t fitLen) const
{
	if (fitLen >= utf16.size()) return utf16.size();
	if (fitLen == 0) return 0;

	const auto IsSentenceMark = [](wchar_t c) -> bool
		{
			return c == L'。' ||
				c == L'！' ||
				c == L'？' ||
				c == L'!' ||
				c == L'?' ||
				c == L'.';
		};

	const auto IsClosingBracket = [](wchar_t c) -> bool
		{
			switch (c)
			{
			case L'」':
			case L'』':
			case L'】':
			case L'》':
			case L'）':
			case L'〕':
			case L'〉':
			case L'〗':
			case L'〙':
			case L'〛':
				return true;
			default:
				return false;
			}
		};

	const auto IsOpeningBracket = [](wchar_t c) -> bool
		{
			switch (c)
			{
			case L'「':
			case L'『':
			case L'【':
			case L'《':
			case L'（':
			case L'〔':
			case L'〈':
			case L'〖':
			case L'〘':
			case L'〚':
				return true;
			default:
				return false;
			}
		};

	// 1. 改行優先
	for (size_t i = fitLen; i > 0; --i)
	{
		if (utf16[i - 1] == L'\n')
			return i;
	}

	// 2. 文末 + 閉じカッコグループ
	for (size_t i = fitLen; i > 0; --i)
	{
		if (!IsSentenceMark(utf16[i - 1]))
			continue;

		size_t j = i;

		// 連続する文末記号
		while (j < utf16.size() && IsSentenceMark(utf16[j]))
			++j;

		// その後ろの閉じカッコも同じグループに含める
		while (j < utf16.size() && IsClosingBracket(utf16[j]))
			++j;

		return j;
	}

	// 3. 読点
	for (size_t i = fitLen; i > 0; --i)
	{
		const wchar_t c = utf16[i - 1];
		if (c == L'、' || c == L',' || c == L'，')
			return i;
	}

	// 4. 始まりカッコの直前で切る
	//    fitLen位置以降に始まりカッコが見えていて、
	//    それが行末側に来そうならその前に戻す
	for (size_t i = fitLen; i > 0; --i)
	{
		if (IsOpeningBracket(utf16[i - 1]))
		{
			// 先頭に始まりカッコしか来ない場合は戻しすぎない
			if (i > 1)
				return i - 1;
		}
	}

	// 5. スペース
	for (size_t i = fitLen; i > 0; --i)
	{
		if (utf16[i - 1] == L' ')
			return i;
	}

	return fitLen;
}

void DialogueView::RefreshVisibleBodyText()
{
	if (m_pages16.empty() || m_pageIndex >= m_pages16.size()) {
		m_bodyBlock.SetTextUtf16(L"");
		return;
	}

	const std::wstring& full = m_pages16[m_pageIndex];

	if (!m_typewriterEnabled) {
		m_bodyBlock.SetTextUtf16(full);
		return;
	}

	const size_t count = (std::min)(m_visibleCharCount, full.size());
	m_bodyBlock.SetTextUtf16(full.substr(0, count));
}

size_t DialogueView::FindBestFitLength(const std::wstring& utf16, UiRenderer& renderer) const
{
	if (utf16.empty()) return 0;

	const float bodyW = (std::max)(1.0f, m_bodyRectPx.right - m_bodyRectPx.left);
	const float bodyH = (std::max)(1.0f, m_bodyRectPx.bottom - m_bodyRectPx.top);

	size_t low = 1;
	size_t high = utf16.size();
	size_t best = 0;

	ui::text::TextBlock temp;
	temp.SetFontId((unsigned char)UiFontId::Default);
	temp.SetLayoutSizePx(bodyW, bodyH);

	while (low <= high) {
		const size_t mid = low + (high - low) / 2;

		std::wstring candidate = utf16.substr(0, mid);
		temp.SetTextUtf16(candidate);

		if (temp.Fits(renderer)) {
			best = mid;
			low = mid + 1;
		}
		else {
			if (mid == 0) break;
			high = mid - 1;
		}
	}

	return best;
}

void DialogueView::AutoSplitBlock(const std::wstring& blockUtf16, UiRenderer& renderer, std::vector<std::wstring>& outPages)
{
	std::wstring remain = blockUtf16;

	while (!remain.empty()) {
		const size_t fitLen = FindBestFitLength(remain, renderer);

		if (fitLen == 0) {
			outPages.emplace_back(remain);
			break;
		}

		if (fitLen >= remain.size()) {
			outPages.emplace_back(remain);
			break;
		}

		size_t cut = FindPreferredBreak(remain, fitLen);
		if (cut == 0 || cut > remain.size()) {
			cut = fitLen;
		}

		std::wstring page = remain.substr(0, cut);
		outPages.emplace_back(std::move(page));

		remain.erase(0, cut);

		while (!remain.empty()) {
			const wchar_t c = remain[0];
			if (c == L'\n' || c == L' ' || c == L'\r' || c == L'\t') {
				remain.erase(remain.begin());
			}
			else {
				break;
			}
		}
	}

	if (outPages.empty()) {
		outPages.emplace_back(L"");
	}
}

void DialogueView::RebuildPages(UiRenderer* renderer)
{
	m_pages16.clear();
	m_pageIndex = 0;
	m_autoTimer = 0.0f;

	const std::wstring normalized = NormalizeBodyTextToUtf16(m_bodyUtf8);

	std::vector<std::wstring> authorBlocks;
	SplitAuthorBlocks(normalized, authorBlocks);

	if (renderer) {
		for (const auto& block : authorBlocks) {
			AutoSplitBlock(block, *renderer, m_pages16);
		}
	}
	else {
		m_pages16 = std::move(authorBlocks);
	}

	if (m_pages16.empty()) {
		m_pages16.emplace_back(L"");
	}

	m_bodyBlock.SetFontId((unsigned char)UiFontId::Default);

	m_visibleCharCount = m_typewriterEnabled ? 0 : m_pages16[0].size();
	m_typewriterAccumulator = 0.0f;
	RefreshVisibleBodyText();

	m_pagesDirty = false;
	if (renderer) {
		m_needsAutoSplit = false;
	}
}

void DialogueView::SetBodyUtf8(const std::string& utf8Body)
{
	m_bodyUtf8 = utf8Body;
	m_finished = false;
	m_visible = true;

	RebuildPages(nullptr);
	m_needsAutoSplit = true;
}

void DialogueView::SetAutoMode(bool enable)
{
	m_autoMode = enable;
	m_autoTimer = 0.0f;
}

void DialogueView::SetAutoAdvanceSeconds(float sec)
{
	m_autoAdvanceSeconds = (sec > 0.05f) ? sec : 0.05f;
}

void DialogueView::Next()
{
	if (m_pages16.empty()) return;

	if (!IsTypewriterFinished()) {
		SkipTypewriter();
		return;
	}

	if (m_pageIndex + 1 < m_pages16.size()) {
		++m_pageIndex;
		m_visibleCharCount = m_typewriterEnabled ? 0 : m_pages16[m_pageIndex].size();
		m_typewriterAccumulator = 0.0f;
		m_nextMarkBlinkTimer = 0.0f;
		m_nextMarkVisible = true;
		RefreshVisibleBodyText();
		m_autoTimer = 0.0f;
		return;
	}

	// 最終ページでさらに Next されたら終了扱い
	m_finished = true;
}

void DialogueView::ResetPage()
{
	m_pageIndex = 0;
	m_autoTimer = 0.0f;
	m_typewriterAccumulator = 0.0f;
	m_nextMarkBlinkTimer = 0.0f;
	m_nextMarkVisible = true;
	m_finished = false;

	if (!m_pages16.empty()) {
		m_visibleCharCount = m_typewriterEnabled ? 0 : m_pages16[0].size();
		RefreshVisibleBodyText();
	}
}

void DialogueView::SetTypewriterEnabled(bool enable)
{
	m_typewriterEnabled = enable;
	RefreshVisibleBodyText();
}

void DialogueView::SetCharsPerSecond(float charsPerSecond)
{
	m_charsPerSecond = (charsPerSecond > 1.0f) ? charsPerSecond : 1.0f;
}

void DialogueView::SkipTypewriter()
{
	if (m_pages16.empty() || m_pageIndex >= m_pages16.size()) return;

	m_visibleCharCount = m_pages16[m_pageIndex].size();
	RefreshVisibleBodyText();
}

bool DialogueView::IsTypewriterFinished() const
{
	if (!m_typewriterEnabled) return true;
	if (m_pages16.empty() || m_pageIndex >= m_pages16.size()) return true;

	return m_visibleCharCount >= m_pages16[m_pageIndex].size();
}

bool DialogueView::HasDialogue() const
{
	return !m_pages16.empty();
}

bool DialogueView::CanNext() const
{
	if (m_pages16.empty()) return false;

	// 文字送り中は全文表示に使える
	if (!IsTypewriterFinished()) return true;

	// 次ページがあるなら進める
	if (m_pageIndex + 1 < m_pages16.size()) return true;

	// 最終ページでも、まだ終了確定していないなら1回受ける
	if (!m_finished) return true;

	return false;
}

bool DialogueView::IsLastPage() const
{
	if (m_pages16.empty()) return true;
	return (m_pageIndex + 1 >= m_pages16.size());
}

size_t DialogueView::GetPageCount() const
{
	return m_pages16.size();
}

size_t DialogueView::GetCurrentPageIndex() const
{
	return m_pageIndex;
}

void DialogueView::SetNextMarkEnabled(bool enable)
{
	m_nextMarkEnabled = enable;
}

void DialogueView::SetNextMarkBlinkEnabled(bool enable)
{
	m_nextMarkBlinkEnabled = enable;
	m_nextMarkBlinkTimer = 0.0f;
	m_nextMarkVisible = true;
}

void DialogueView::SetNextMarkBlinkInterval(float seconds)
{
	m_nextMarkBlinkInterval = (seconds > 0.05f) ? seconds : 0.05f;
}

bool DialogueView::IsFinished() const
{
	return m_finished;
}

void DialogueView::Close()
{
	m_finished = true;
	m_visible = false;
}

void DialogueView::ClearFinished()
{
	m_finished = false;
}

void DialogueView::SetVisible(bool visible)
{
	m_visible = visible;
}

bool DialogueView::IsVisible() const
{
	return m_visible;
}

void DialogueView::Update(float dt)
{
	if (!m_pages16.empty() && m_pageIndex < m_pages16.size()) {
		if (m_typewriterEnabled && !IsTypewriterFinished()) {
			m_typewriterAccumulator += dt;

			const float secPerChar = 1.0f / m_charsPerSecond;
			while (m_typewriterAccumulator >= secPerChar) {
				m_typewriterAccumulator -= secPerChar;
				++m_visibleCharCount;

				if (m_visibleCharCount >= m_pages16[m_pageIndex].size()) {
					m_visibleCharCount = m_pages16[m_pageIndex].size();
					break;
				}
			}

			RefreshVisibleBodyText();
		}
	}

	// ▼点滅
	if (m_nextMarkEnabled && IsTypewriterFinished()) {
		if (m_nextMarkBlinkEnabled) {
			m_nextMarkBlinkTimer += dt;
			if (m_nextMarkBlinkTimer >= m_nextMarkBlinkInterval) {
				m_nextMarkBlinkTimer = 0.0f;
				m_nextMarkVisible = !m_nextMarkVisible;
			}
		}
		else {
			m_nextMarkVisible = true;
		}
	}
	else {
		m_nextMarkBlinkTimer = 0.0f;
		m_nextMarkVisible = true;
	}

	if (!m_autoMode) return;
	if (m_pages16.empty()) return;

	if (!IsTypewriterFinished()) return;
	if (m_pageIndex + 1 >= m_pages16.size()) return;

	m_autoTimer += dt;
	if (m_autoTimer >= m_autoAdvanceSeconds) {
		Next();
	}
}

void DialogueView::Draw(UiRenderer& renderer)
{
	if (!m_visible) return;

	if (m_pagesDirty || m_needsAutoSplit) {
		RebuildPages(&renderer);
	}

	renderer.FillBackplate(m_outerRectPx);
	renderer.PushClip(m_outerRectPx);

	m_nameBlock.Draw(renderer, D2D1::Point2F(m_nameRectPx.left, m_nameRectPx.top));
	m_bodyBlock.Draw(renderer, D2D1::Point2F(m_bodyRectPx.left, m_bodyRectPx.top));

	if (m_nextMarkEnabled && IsTypewriterFinished() && m_nextMarkVisible) {
		const float markX = m_bodyRectPx.right - 24.0f;
		const float markY = m_bodyRectPx.bottom - 28.0f;
		m_nextMarkBlock.Draw(renderer, D2D1::Point2F(markX, markY));
	}

	renderer.PopClip();
}