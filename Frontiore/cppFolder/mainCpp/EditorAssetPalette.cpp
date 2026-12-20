#include "../../headerFolder/mainHeader/EditorAssetPalette.h"

#include "../../headerFolder/mainHeader/RootGameData.h"
//RootGameData::externalTexturesを使うために必要

#include "../../headerFolder/System/ExternalTextureManager.h"
//ExternalTextureEntry・GetSortedIDs()・FindEntry()を使うために必要

#include "../../headerFolder/mainHeader/PaletteAssetTable.h"
//第11週-M4：MakeShapeInput()・CalcBlockShape()を、設定ウィンドウのプレビューで使うために必要

#include "../../headerFolder/System/ToastNotification.h"
//フォルダを開けなかった時の失敗トーストに使う

#include "../../headerFolder/System/ConsoleLogger.h"
//Utf8ToWide()（UTF-8→ワイド文字列の変換）を使うために必要

#include "imgui/imgui.h"
//ImGuiの各種描画関数を使うために必要

#include "../../headerFolder/System/ToolUi.h"
//【ステージエディタの道具箱】説明の部品（HelpMarker）を使うために必要

#include <Windows.h>
#include <shellapi.h>
//ShellExecuteW（エクスプローラーでフォルダを開く）を使うために必要

#include <filesystem>
//フォルダの存在確認・作成・絶対パス化（例外を投げない版）に使う
#include <system_error>
//std::error_code を使うために必要（例外を投げない版のfilesystem関数に渡す）

#include <unordered_map>
//ファイル名ごとの出現回数を数えるために必要
#include <algorithm>
//std::minを使うために必要

//ShellExecuteWを使うためのライブラリ。Renderer.h等と同じ、使う側で#pragma commentする流儀に揃える
#pragma comment(lib, "Shell32.lib")

namespace {

	//サムネイル1枠の大きさ（1辺のピクセル数。仕様4.4のM1-2）
	//【ステージエディタの道具箱】56→64。1行に並べる数は固定（3）をやめ、タブの幅から決める（DrawLibraryContents）
	constexpr float THUMBNAIL_CELL_SIZE = 64.0f;

	//アクティブ画像の枠に重ねる、目立つ色の太い矩形の色（黄色系）
	constexpr ImU32 ACTIVE_FRAME_COLOR = IM_COL32(255, 220, 0, 255);
	//フォルダから消えた画像に重ねる、赤い矩形の色
	constexpr ImU32 MISSING_FRAME_COLOR = IM_COL32(220, 60, 60, 255);
	//フォルダから消えた画像を暗く見せるための色（AddImageの色引数に渡す）
	constexpr ImU32 MISSING_TINT_COLOR = IM_COL32(90, 90, 90, 255);
	//第11週-M4：完全に透明な画像（外接矩形なし）に重ねる、黄色の矩形の色（M4-9）
	constexpr ImU32 WARNING_FRAME_COLOR = IM_COL32(230, 200, 40, 255);

	//一覧に並べる1項目分の情報（フレームをまたいで保持しない一時データ。第10週のルール）
	struct LibraryItem {

		PaletteAssetRef ref;						//この項目が指す画像（内蔵か外部か＋ID）
		ID3D11ShaderResourceView* srv = nullptr;	//描画に使うSRV（フレームをまたいで保持しない）
		int imageWidth = -1;						//画像の横幅（不明なときは-1のまま）
		int imageHeight = -1;						//画像の縦幅（不明なときは-1のまま）
		std::string displayName;					//「選択中：〜」やボタン下に出す名前（重複時のみフォルダ名付き）
		std::string tooltipPath;					//ツールチップに出す相対パス（または内蔵の説明文）
		std::string typeLabel;						//ツールチップの「種別」欄に出す文字列
		bool isMissing = false;					//フォルダから消えているか（押せない・暗く赤枠にする対象）
		bool hasNoOpaqueBounds = false;			//第11週-M4：外接矩形なし＝完全に透明な画像（M4-9）
	};

	//ExtractFileName()は第11週-M5で無名namespaceの外（このファイルの末尾）へ移した。
	//ヘッダー（EditorAssetPalette.h）で宣言し、PaletteAssetTable（引き直しの4段目）と共有するため

	//相対パスから「フォルダ名/ファイル名」を組み立てる（同名ファイルが他のフォルダにもある場合の表示用）
	//直下（フォルダ無し）の場合は、区別する相手がいないのでファイル名だけを返す
	std::string ExtractFolderQualifiedName(const std::string& relativePath) {
		size_t lastSep = relativePath.find_last_of("/\\");
		if (lastSep == std::string::npos) {
			return relativePath;
		}
		std::string fileName = relativePath.substr(lastSep + 1);
		std::string beforeFile = relativePath.substr(0, lastSep);

		//ファイル名の手前をさらに区切って、直近のフォルダ名だけを取り出す
		size_t secondLastSep = beforeFile.find_last_of("/\\");
		std::string folderName = (secondLastSep == std::string::npos)
			? beforeFile
			: beforeFile.substr(secondLastSep + 1);

		return folderName + "/" + fileName;
	}

	//一覧に並べる項目を作る（M1-3・M1-4のとおり。毎フレーム作り直す＝フレームをまたいで保持しない）
	std::vector<LibraryItem> BuildLibraryItems(ID3D11ShaderResourceView* builtinSrv) {

		std::vector<LibraryItem> items;

		//1. 先頭に標準ブロック（内蔵。TERRAIN_BLOCK_PATHの画像）を必ず1件置く
		LibraryItem builtinItem;
		builtinItem.ref = PaletteAssetRef{ .isBuiltIn = true, .assetID = 0 };
		builtinItem.srv = builtinSrv;
		builtinItem.displayName = "標準ブロック（内蔵）";
		builtinItem.tooltipPath = "標準ブロック（内蔵）";
		builtinItem.typeLabel = "内蔵";
		items.push_back(builtinItem);

		//2. マネージャーの並び順（表示名順）を、フレームをまたがず毎回引き直す
		const std::vector<uint32_t>& sortedIDs = RootGameData::externalTextures.GetSortedIDs();

		//表示名の重複判定のため、対象になる項目のファイル名だけを先に数えておく
		std::unordered_map<std::string, int> fileNameCount;
		for (uint32_t id : sortedIDs) {
			const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(id);
			if (entry == nullptr) {
				continue;
			}
			//Enemyは出さない（M1-3）
			if (entry->assetType == AssetType::Enemy) {
				continue;
			}
			fileNameCount[ExtractFileName(entry->displayName)]++;
		}

		//実際に並べる項目を作る
		for (uint32_t id : sortedIDs) {
			const ExternalTextureEntry* entry = RootGameData::externalTextures.FindEntry(id);
			if (entry == nullptr) {
				continue;
			}
			if (entry->assetType == AssetType::Enemy) {
				continue;
			}

			LibraryItem item;
			item.ref = PaletteAssetRef{ .isBuiltIn = false, .assetID = id };
			item.srv = entry->srv.Get(); //isMissingでもSRVは残っているので、暗く描くための元絵として使える
			item.imageWidth = entry->imageWidth;
			item.imageHeight = entry->imageHeight;
			item.isMissing = entry->isMissing;
			item.hasNoOpaqueBounds = !entry->hasOpaqueBounds; //第11週-M4：完全に透明な画像の警告（M4-9）
			item.tooltipPath = entry->displayName;
			item.typeLabel = (entry->assetType == AssetType::Block) ? "ブロック" : "未分類";

			//同じファイル名が他の項目にもあるときだけ「フォルダ名/ファイル名」にする（M1-4）
			std::string fileName = ExtractFileName(entry->displayName);
			item.displayName = (fileNameCount[fileName] > 1)
				? ExtractFolderQualifiedName(entry->displayName)
				: fileName;

			items.push_back(item);
		}

		return items;
	}

	//1項目分のサムネイルボタンのクリック結果（第11週-M2：上のパレットの右クリック受け口のためbool2つに拡張）
	struct ItemInteraction {
		bool leftClicked = false;  //左クリックされ、かつ押せる状態（isMissingでない）
		bool rightClicked = false; //右クリックされた（isMissingでも拾う。M2では受け口のみ・M4で使う）
	};

	//1項目分のサムネイルボタンを描く（cellSize四方・InvisibleButton＋AddImageの組み合わせ。M1ステップ6）
	//cellSizeは呼び出し側が指定する（右パネル＝56px、第11週-M2の上のパレット＝40px、で共用する）
	ItemInteraction DrawLibraryItem(const LibraryItem& item, float cellSize, bool isActive) {

		//クリック判定・マウスの乗り判定用の透明ボタンを、cellSize四方でまず置く
		//（ImGui::ImageButtonだと画像の縦横比を保ったまま置けず、クリック範囲も画像サイズでバラつくため、
		//　「判定は常にcellSize四方、絵だけを中に収めて描く」ためにInvisibleButton＋AddImageの形にする）
		if (item.isMissing) {
			ImGui::BeginDisabled();
		}

		bool clicked = ImGui::InvisibleButton("libItem", ImVec2(cellSize, cellSize));
		//右クリックはBeginDisabled中でも拾えるよう、IsItemClickedで別途確認する
		bool rightClicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);

		if (item.isMissing) {
			ImGui::EndDisabled();
		}

		//今置いたボタンの矩形（画面座標）を取得する
		ImVec2 cellMin = ImGui::GetItemRectMin();
		ImVec2 cellMax = ImGui::GetItemRectMax();

		ImDrawList* drawList = ImGui::GetWindowDrawList();

		//画像を、比率を保ったまま枠の中央に収めて描く（F9の一覧と同じ計算。M1-2）
		if (item.srv != nullptr && item.imageWidth > 0 && item.imageHeight > 0) {

			float scale = (std::min)(
				cellSize / static_cast<float>(item.imageWidth),
				cellSize / static_cast<float>(item.imageHeight));

			float drawW = static_cast<float>(item.imageWidth) * scale;
			float drawH = static_cast<float>(item.imageHeight) * scale;

			//枠の中央に置くためのオフセット
			float offsetX = (cellSize - drawW) * 0.5f;
			float offsetY = (cellSize - drawH) * 0.5f;

			ImVec2 imgMin(cellMin.x + offsetX, cellMin.y + offsetY);
			ImVec2 imgMax(imgMin.x + drawW, imgMin.y + drawH);

			//消えた画像は暗い色でティントする。それ以外は白（そのままの色）
			ImU32 tint = item.isMissing ? MISSING_TINT_COLOR : IM_COL32_WHITE;

			drawList->AddImage((ImTextureID)(intptr_t)item.srv, imgMin, imgMax, ImVec2(0, 0), ImVec2(1, 1), tint);
		}
		else if (item.srv != nullptr) {
			//画像サイズが不明（内蔵画像など）なときは、枠いっぱいに描く
			ImU32 tint = item.isMissing ? MISSING_TINT_COLOR : IM_COL32_WHITE;
			drawList->AddImage((ImTextureID)(intptr_t)item.srv, cellMin, cellMax, ImVec2(0, 0), ImVec2(1, 1), tint);
		}

		//アクティブ画像：枠を目立つ色で囲む（M1-5）
		if (isActive) {
			drawList->AddRect(cellMin, cellMax, ACTIVE_FRAME_COLOR, 0.0f, 0, 3.0f);
		}

		//フォルダから消えた画像：赤枠を重ねる（M1-5）
		if (item.isMissing) {
			drawList->AddRect(cellMin, cellMax, MISSING_FRAME_COLOR, 0.0f, 0, 2.0f);
		}
		//第11週-M4：完全に透明な画像（消えてはいないもの）：黄色の枠を重ねる（M4-9）
		else if (item.hasNoOpaqueBounds) {
			drawList->AddRect(cellMin, cellMax, WARNING_FRAME_COLOR, 0.0f, 0, 2.0f);
		}

		//ツールチップ（M1-4）。BeginDisabled中は素のIsItemHoveredがfalseを返すため、
		//AllowWhenDisabledを付けて、消えた画像にもツールチップが出るようにする
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
			ImGui::BeginTooltip();
			ImGui::TextUnformatted(item.tooltipPath.c_str());
			if (item.imageWidth > 0 && item.imageHeight > 0) {
				ImGui::Text("サイズ：%d x %d", item.imageWidth, item.imageHeight);
			}
			ImGui::Text("種別：%s", item.typeLabel.c_str());
			if (item.isMissing) {
				ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "フォルダから消えています");
			}
			else if (item.hasNoOpaqueBounds) {
				//第11週-M4（M4-9）：置くことはできるが、見えず当たり判定も無いことを知らせる
				ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.3f, 1.0f), "完全に透明な画像です（置いても見えず、当たり判定もありません）");
			}
			ImGui::EndTooltip();
		}

		ItemInteraction interaction;
		//押せない項目（isMissing）は、クリックされていても「選ばれた」扱いにしない
		interaction.leftClicked = (!item.isMissing) && clicked;
		interaction.rightClicked = rightClicked;
		return interaction;
	}

	//「外部画像フォルダを開く」ボタンの処理（M1ステップ4）
	void DrawOpenFolderButton() {

		if (!ImGui::Button("外部画像フォルダを開く", ImVec2(-1.0f, 0.0f))) {
			return;
		}

		//UTF-8のstd::stringを、先にワイド文字列へ変換してからpathを組み立てる
		//（C++20の補足：narrow文字列のままstd::filesystem::pathへ渡すと、
		//　日本語を含むパスでは環境のANSIコードページに依存して文字化けする恐れがあるため、
		//　MultiByteToWideChar経由のstd::wstringを挟んで回避する）
		std::wstring widePath = ConsoleLogger::Utf8ToWide(RootGameData::externalTextures.GetExternalFolderDisplayPath());
		std::filesystem::path folderPath(widePath);

		std::error_code ec;

		//絶対パスでなければ絶対パスにする（共通事項8：例外を投げない版を使う）
		if (folderPath.is_relative()) {
			std::filesystem::path absolutePath = std::filesystem::absolute(folderPath, ec);
			if (ec) {
				ToastNotification::ShowFailure("外部画像フォルダを作成できませんでした");
				return;
			}
			folderPath = absolutePath;
		}

		//フォルダが無ければ作り直す（M1-7）
		if (!std::filesystem::exists(folderPath, ec)) {
			std::filesystem::create_directories(folderPath, ec);
			if (ec) {
				ToastNotification::ShowFailure("外部画像フォルダを作成できませんでした");
				return;
			}
		}

		//エクスプローラーで開く。戻り値はHINSTANCEだが、実体は整数値で「32以下なら失敗」という約束になっている
		HINSTANCE execResult = ShellExecuteW(nullptr, L"open", folderPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
		if (reinterpret_cast<intptr_t>(execResult) <= 32) {
			ToastNotification::ShowFailure("外部画像フォルダを開けませんでした");
		}
	}

} //無名namespace

PaletteDrawResult EditorAssetPalette::DrawLibraryContents(const LibraryPanelContext& ctx) {

	PaletteDrawResult result;

	//【ステージエディタの道具箱】窓を開く所（位置・大きさ・Begin/End）は無くした（道具箱の「画像」タブの中で呼ばれる）

	//一番上：外部画像フォルダを開くボタン（M1-7）
	DrawOpenFolderButton();
	ImGui::Separator();

	//一覧に並べる項目を作る（毎フレーム作り直す。フレームをまたいで保持しない）
	std::vector<LibraryItem> items = BuildLibraryItems(ctx.builtinSrv);

	//【ステージエディタの道具箱】1行に並べる数を、タブの幅から決める（最低1つ）
	//（枠の幅＋隙間）が何個入るか。最後の枠の右には隙間が要らないので、幅に隙間1つ分を足してから割る
	const float spacing = ImGui::GetStyle().ItemSpacing.x;
	const int columns = (std::max)(1, static_cast<int>((ImGui::GetContentRegionAvail().x + spacing) / (THUMBNAIL_CELL_SIZE + spacing)));

	//「選択中：〜」が常に見えるよう、一覧部分だけ高さを決めた子ウィンドウに入れる（M1ステップ8のつまずきやすい点）
	//【ステージエディタの道具箱】下に空ける高さを、ピクセルの数字（46）から文字の高さ基準に変えた（線＋折り返し2行分）
	const float reservedHeight = ImGui::GetTextLineHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	float listHeight = ImGui::GetContentRegionAvail().y - reservedHeight;
	if (listHeight < 0.0f) {
		listHeight = 0.0f;
	}
	ImGui::BeginChild("AssetLibraryList", ImVec2(0.0f, listHeight), false);

	std::string activeDisplayName = "標準ブロック（内蔵）";

	for (size_t i = 0; i < items.size(); ++i) {
		const LibraryItem& item = items[i];
		bool isActive = (item.ref == m_activeRef);

		if (isActive) {
			activeDisplayName = item.displayName;
		}

		//同じ名前のボタンを区別するため、項目ごとにIDのスコープを分ける
		ImGui::PushID(static_cast<int>(i));
		ItemInteraction interaction = DrawLibraryItem(item, THUMBNAIL_CELL_SIZE, isActive);
		ImGui::PopID();

		if (interaction.leftClicked) {
			//M1ステップ10：押した画像をアクティブにする（配置への反映はM2）
			m_activeRef = item.ref;
			m_activatedFlag = true; //第11週-M6：画像を押したことをsceneEditorへ知らせる（選択モードを終えるため）

			//今のカテゴリがブロック以外なら、「ブロックへ切り替えてほしい」フラグを立てる
			//（パレット自身はsceneEditorのカテゴリを直接書き換えない）
			if (ctx.currentCategory != Category_Block) {
				result.wantsSwitchToBlockCategory = true;
			}
		}

		//第11週-M4（M4-7）：右クリックで設定ウィンドウを開く受け口。標準ブロック・消えた画像では開かない
		if (interaction.rightClicked && !item.ref.isBuiltIn && !item.isMissing) {
			result.rightClickedValid = true;
			result.rightClickedRef = item.ref;
		}

		//columns 個ごとに改行、それ以外は同じ行に並べる（M1ステップ6。【ステージエディタの道具箱】3固定→幅から決めた数）
		bool isLastInRow = ((i + 1) % static_cast<size_t>(columns) == 0);
		bool isLastItem = (i + 1 == items.size());
		if (!isLastInRow && !isLastItem) {
			ImGui::SameLine();
		}
	}

	//外部画像が1枚も無いとき（先頭の標準ブロックしか無いとき）の案内文（M1-8）
	if (items.size() <= 1) {
		ImGui::TextWrapped("外部画像フォルダにPNGを入れると、ここに並びます");
	}

	ImGui::EndChild();

	//パネルの一番下：「選択中：〜」を折り返しで表示する（M1-4）
	ImGui::Separator();
	ImGui::TextWrapped("選択中：%s", activeDisplayName.c_str());

	return result;
}

//第11週-M2：上のパレット（このステージで使っている画像）を描く（M2ステップ7）
PaletteDrawResult EditorAssetPalette::DrawStagePaletteStrip(const StagePaletteStripContext& ctx) {

	PaletteDrawResult result;

	//上のパレットのサムネイルの大きさ（M2-8）
	//【ステージエディタの道具箱】40→64（上の帯の1段目が道具箱へ移り、空いた高さを使う）
	constexpr float STRIP_THUMBNAIL_SIZE = 64.0f;

	//先頭に「このステージの画像 N／119」と説明（【ステージエディタの道具箱】旧：「使用中 N／119」）
	ImGui::Text("このステージの画像 %d／119", ctx.usedCount);
	ToolUi::HelpMarker("ステージ1つに使える画像は 119 種類まで。左クリックで選ぶ。右クリックで画像の設定を開く。");

	//横スクロールできる子ウィンドウに、サムネイルを横一列で並べる
	ImGui::BeginChild("StagePaletteStrip", ImVec2(0.0f, STRIP_THUMBNAIL_SIZE + 12.0f), false, ImGuiWindowFlags_HorizontalScrollbar);

	for (size_t i = 0; i < ctx.items.size(); ++i) {
		const StagePaletteItem& stripItem = ctx.items[i];
		bool isActive = (stripItem.ref == m_activeRef);

		//DrawLibraryItem()（右パネルと共用）に渡すため、一時的にLibraryItemへ詰め替える
		LibraryItem tempItem;
		tempItem.ref = stripItem.ref;
		tempItem.srv = stripItem.srv;
		tempItem.imageWidth = stripItem.imageWidth;
		tempItem.imageHeight = stripItem.imageHeight;
		tempItem.isMissing = stripItem.isMissing;
		tempItem.hasNoOpaqueBounds = stripItem.hasNoOpaqueBounds;
		tempItem.tooltipPath = stripItem.displayName;
		tempItem.typeLabel = stripItem.ref.isBuiltIn ? "内蔵" : "ブロック";

		ImGui::PushID(static_cast<int>(i));
		ItemInteraction interaction = DrawLibraryItem(tempItem, STRIP_THUMBNAIL_SIZE, isActive);
		ImGui::PopID();

		if (interaction.leftClicked) {
			//M2ステップ7：左クリックでその画像をアクティブにする（カテゴリがギミックならブロックへ）
			m_activeRef = stripItem.ref;
			m_activatedFlag = true; //第11週-M6：画像を押したことをsceneEditorへ知らせる（選択モードを終えるため）
			if (ctx.currentCategory != Category_Block) {
				result.wantsSwitchToBlockCategory = true;
			}
		}

		//第11週-M4（M4-7）：右クリックで設定ウィンドウを開く受け口。標準ブロック・消えた画像では開かない
		if (interaction.rightClicked && !stripItem.ref.isBuiltIn && !stripItem.isMissing) {
			result.rightClickedValid = true;
			result.rightClickedRef = stripItem.ref;
		}

		if (i + 1 < ctx.items.size()) {
			ImGui::SameLine();
		}
	}

	ImGui::EndChild();

	return result;
}

//========================================================================
//第11週-M4：画像の設定ウィンドウ（M4-7・M4-8）
//========================================================================

void EditorAssetPalette::OpenSettingsWindow(const PaletteAssetRef& ref, const std::string& displayName,
	int32_t currentPivotAnchor, float currentPivotOffsetX, float currentPivotOffsetY) {

	m_isSettingsOpen = true;
	m_settingsTarget = ref;
	m_settingsDisplayName = displayName;

	//編集中の値に、今の1件分の情報の値を写す（M4ステップ9の流れ1）
	m_editPivotAnchor = currentPivotAnchor;
	m_editPivotOffsetX = currentPivotOffsetX;
	m_editPivotOffsetY = currentPivotOffsetY;
}

void EditorAssetPalette::DrawSettingsWindow(const ExternalTextureEntry* entry) {

	if (!m_isSettingsOpen) {
		return;
	}

	ImGui::SetNextWindowSize(ImVec2(340.0f, 460.0f), ImGuiCond_FirstUseEver);

	//ウィンドウ名は他と重ならない固定の一意な名前にする（つまずきやすい点。第9週-M5の教訓）
	//第2引数に&m_isSettingsOpenを渡すと、×ボタンでも閉じられる
	if (!ImGui::Begin("AssetSettingsWindow", &m_isSettingsOpen)) {
		ImGui::End();
		return;
	}

	ImGui::TextWrapped("%s", m_settingsDisplayName.c_str());
	ImGui::Separator();

	if (entry == nullptr) {
		//対象が今フレーム見つからない（消えた等）。M4ではこの状態の追従はしない（M5で実装）
		ImGui::TextWrapped("この画像は現在参照できません。");
		ImGui::End();
		return;
	}

	//編集中のピボットを使ってCalcBlockShapeを呼ぶ（M4ステップ9の流れ3）
	//透過・外接矩形は今の1件分の情報の値、ピボットだけ編集中の値にした合成入力を作る
	BlockShapeInput previewInput = MakeShapeInput(*entry);
	previewInput.pivot = static_cast<PivotAnchor>(m_editPivotAnchor);
	previewInput.pivotOffsetX = m_editPivotOffsetX;
	previewInput.pivotOffsetY = m_editPivotOffsetY;
	BlockShape previewShape = CalcBlockShape(previewInput);

	//マスのプレビュー：正方形の枠（128px四方）に、描く矩形（画像）と当たり判定の矩形（線）を描く
	constexpr float PREVIEW_CELL_SIZE = 128.0f;
	ImVec2 cellMin = ImGui::GetCursorScreenPos();
	ImVec2 cellMax(cellMin.x + PREVIEW_CELL_SIZE, cellMin.y + PREVIEW_CELL_SIZE);
	ImGui::Dummy(ImVec2(PREVIEW_CELL_SIZE, PREVIEW_CELL_SIZE));

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->AddRect(cellMin, cellMax, IM_COL32(150, 150, 150, 255));

	//割合（左=0・右=1、下=0・上=1）を、正方形の枠内の画面座標へ変換する
	//（下=0が画面の下＝cellMax.y側になるようY方向を反転させる）
	auto ToScreen = [&](float u, float v) {
		return ImVec2(cellMin.x + u * PREVIEW_CELL_SIZE, cellMax.y - v * PREVIEW_CELL_SIZE);
		};

	if (entry->srv.Get() != nullptr) {
		ImVec2 drawMinPx = ToScreen(previewShape.drawMin.x, previewShape.drawMax.y);
		ImVec2 drawMaxPx = ToScreen(previewShape.drawMax.x, previewShape.drawMin.y);
		drawList->AddImage((ImTextureID)(intptr_t)entry->srv.Get(), drawMinPx, drawMaxPx);
	}

	if (previewShape.hasCollider) {
		ImVec2 colMinPx = ToScreen(previewShape.colMin.x, previewShape.colMax.y);
		ImVec2 colMaxPx = ToScreen(previewShape.colMax.x, previewShape.colMin.y);
		drawList->AddRect(colMinPx, colMaxPx, IM_COL32(255, 220, 0, 255), 0.0f, 0, 2.0f);
	}

	ImGui::Separator();

	//1マスいっぱいになる画像は、寄せ位置・微調整を押せなくする（M4-7・新1）
	bool isFullCell = previewShape.isFullCell;

	if (isFullCell) {
		ImGui::BeginDisabled();
	}

	//3×3の寄せ位置ボタン
	static constexpr PivotAnchor kAnchorGrid[3][3] = {
		{ PivotAnchor::TopLeft, PivotAnchor::Top, PivotAnchor::TopRight },
		{ PivotAnchor::Left, PivotAnchor::Center, PivotAnchor::Right },
		{ PivotAnchor::BottomLeft, PivotAnchor::Bottom, PivotAnchor::BottomRight },
	};
	static constexpr const char* kAnchorLabel[3][3] = {
		{ "TL", "T", "TR" },
		{ "L", "C", "R" },
		{ "BL", "B", "BR" },
	};

	for (int row = 0; row < 3; ++row) {
		for (int col = 0; col < 3; ++col) {

			PivotAnchor anchor = kAnchorGrid[row][col];
			bool isSelected = (static_cast<int32_t>(anchor) == m_editPivotAnchor);

			//今の寄せ位置を強調する（M4-7）
			if (isSelected) {
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.55f, 1.0f, 1.0f));
			}

			ImGui::PushID(row * 3 + col);
			if (ImGui::Button(kAnchorLabel[row][col], ImVec2(36.0f, 32.0f))) {
				m_editPivotAnchor = static_cast<int32_t>(anchor);
			}
			ImGui::PopID();

			if (isSelected) {
				ImGui::PopStyleColor();
			}

			if (col < 2) {
				ImGui::SameLine();
			}
		}
	}

	//微調整のスライダー（範囲-0.5～0.5。実際にはCalcBlockShape側でマスからはみ出さないよう制限される）
	ImGui::SliderFloat("微調整X", &m_editPivotOffsetX, -0.5f, 0.5f);
	ImGui::SliderFloat("微調整Y", &m_editPivotOffsetY, -0.5f, 0.5f);

	if (isFullCell) {
		ImGui::EndDisabled();
		ImGui::TextWrapped("この画像は1マスいっぱいに表示されるため、寄せ位置は使われません");
	}

	ImGui::Separator();

	if (ImGui::Button("適用")) {
		//要求を覚えるだけで、実際の処理はsceneEditorのFrameUpdateの4番目で行う（M4-8）
		m_pendingApplyRequest.isValid = true;
		m_pendingApplyRequest.assetID = m_settingsTarget.assetID;
		m_pendingApplyRequest.pivotAnchor = m_editPivotAnchor;
		m_pendingApplyRequest.pivotOffsetX = m_editPivotOffsetX;
		m_pendingApplyRequest.pivotOffsetY = m_editPivotOffsetY;
	}
	ImGui::SameLine();
	if (ImGui::Button("元に戻す")) {
		//今の1件分の情報の値に、編集中の値を戻す
		m_editPivotAnchor = entry->pivotAnchor;
		m_editPivotOffsetX = entry->pivotOffsetX;
		m_editPivotOffsetY = entry->pivotOffsetY;
	}
	ImGui::SameLine();
	if (ImGui::Button("閉じる")) {
		m_isSettingsOpen = false;
	}

	ImGui::End();
}

bool EditorAssetPalette::TryPopApplyRequest(PivotApplyRequest& out) {

	if (!m_pendingApplyRequest.isValid) {
		return false;
	}

	out = m_pendingApplyRequest;
	m_pendingApplyRequest = PivotApplyRequest{}; //取り出したら空に戻す（isValid=false）
	return true;
}

void EditorAssetPalette::CloseSettingsWindowAndDiscardRequest() {
	m_isSettingsOpen = false;
	m_pendingApplyRequest = PivotApplyRequest{};
}

bool EditorAssetPalette::ConsumeActivatedFlag() {
	//今の値を返しつつ、フラグを下ろす（「取り出す」＝1回の押下につき1回だけtrue）
	const bool wasActivated = m_activatedFlag;
	m_activatedFlag = false;
	return wasActivated;
}

//相対パス（表示名）から、最後の区切り文字（/ または \）より後ろ＝ファイル名だけを取り出す
//第11週-M5：無名namespaceの外へ出し、ヘッダーで宣言してPaletteAssetTable（引き直しの4段目）と共有する
std::string ExtractFileName(const std::string& relativePath) {
	size_t sepPos = relativePath.find_last_of("/\\");
	if (sepPos == std::string::npos) {
		return relativePath; //区切り文字が無い＝そのままファイル名
	}
	return relativePath.substr(sepPos + 1);
}
