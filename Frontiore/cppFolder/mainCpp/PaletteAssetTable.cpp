#include "../../headerFolder/mainHeader/PaletteAssetTable.h"

#include "../../headerFolder/System/ExternalTextureManager.h"
//ExternalTextureManager・ExternalTextureEntryの実体を使うために必要

#include "../../headerFolder/System/ConsoleLogger.h"
//ログ出力（第11週-M5：記録の切り詰め・組み立て・引き直しの個々の内容）に使う

#include "../../headerFolder/System/ToastNotification.h"
//トースト（第11週-M5：引き直しの結果）に使う

#include <cstring>
//std::memcpy（記録の表示名のコピー）を使うために必要

#include <unordered_set>
//std::unordered_set（ロード時の同じ枠番号の重複検出）を使うために必要

namespace {

	//第11週-M5（M5-5）：表示名（UTF-8）を、固定長の欄へ末尾0付きでコピーする
	//欄に収まらない場合は「文字の途中で切らない」ように、UTF-8の先頭バイトの位置まで戻して切る
	//（UTF-8では、文字の2バイト目以降＝続きのバイトは、上位2ビットが10（0x80〜0xBF）になっている。
	//　切る位置のバイトが続きのバイトなら、その文字はまたがっているので、先頭バイトが見つかるまで後ろへ戻る）
	void CopyDisplayNameToRecord(const std::string& displayName, char (&dst)[PALETTE_ASSET_RECORD_NAME_SIZE]) {

		//末尾の0のために1バイト空けた、書き込める最大のバイト数
		const size_t maxBytes = PALETTE_ASSET_RECORD_NAME_SIZE - 1;

		size_t copyLength = displayName.size();

		if (copyLength > maxBytes) {

			//いったん上限で切り、切る位置（＝最初に捨てるバイト）が続きのバイトなら、先頭バイトまで戻す
			copyLength = maxBytes;
			while (copyLength > 0) {
				const unsigned char byteAtCut = static_cast<unsigned char>(displayName[copyLength]);
				const bool isContinuationByte = ((byteAtCut & 0xC0) == 0x80);
				if (!isContinuationByte) {
					break; //ここから始まるのは文字の先頭なので、その手前で切ってよい
				}
				copyLength--;
			}

			ConsoleLogger::LogF("[PaletteAssetTable] 表示名が長すぎるため{}バイトで切り詰めました：{}", copyLength, displayName);
		}

		//欄を0で埋めてからコピーする（末尾の0を保証する）
		std::memset(dst, 0, PALETTE_ASSET_RECORD_NAME_SIZE);
		if (copyLength > 0) {
			std::memcpy(dst, displayName.data(), copyLength);
		}
	}

	//記録の表示名（固定長・末尾0）をstd::stringへ戻す（0が無くても欄の大きさで止まる）
	std::string RecordNameToString(const char (&src)[PALETTE_ASSET_RECORD_NAME_SIZE]) {
		size_t length = 0;
		while (length < PALETTE_ASSET_RECORD_NAME_SIZE && src[length] != '\0') {
			length++;
		}
		return std::string(src, length);
	}

	//表示名の一覧から、失敗トーストの文言を組み立てる（先頭の名前＋他○件。共通事項7）
	std::string BuildNamesMessage(const std::string& prefix, const std::vector<std::string>& names, const std::string& suffix) {
		std::string message = prefix + names.front();
		if (names.size() >= 2) {
			message += " 他" + std::to_string(names.size() - 1) + "件";
		}
		message += suffix;
		return message;
	}

} //無名namespace

void PaletteAssetTable::ResetForNewStage() {

	//全枠をいったん未使用へ戻す
	for (auto& slot : m_slots) {
		slot = PaletteSlot{};
	}

	//1番の枠だけ、最初から内蔵（標準ブロック）にしておく（M2-1）
	PaletteSlot& firstSlot = m_slots[PALETTE_SLOT_MIN];
	firstSlot.kind = PaletteSlotKind::BuiltIn;
	firstSlot.assetID = 0;
	firstSlot.originHash = 0;
	firstSlot.displayName = "標準ブロック（内蔵）";
}

int PaletteAssetTable::FindSlot(const PaletteAssetRef& ref) const {

	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
		const PaletteSlot& slot = m_slots[i];

		if (ref.isBuiltIn) {
			//内蔵：状態が内蔵の最初の枠
			if (slot.kind == PaletteSlotKind::BuiltIn) {
				return i;
			}
		}
		else {
			//外部：状態が外部かつIDが一致する枠
			if (slot.kind == PaletteSlotKind::External && slot.assetID == ref.assetID) {
				return i;
			}
		}
	}

	return -1;
}

int PaletteAssetTable::FindOrAllocateSlot(
	const PaletteAssetRef& ref,
	const std::string& displayName,
	uint32_t originHash,
	const std::array<int, PALETTE_SLOT_ARRAY_SIZE>& usage,
	const std::function<bool(int)>& canReclaim) {

	//既に割り当て済みならそれを返す（探す/割り当てるをまとめて行う関数のため）
	int existing = FindSlot(ref);
	if (existing != -1) {
		return existing;
	}

	//未使用の最初の枠を探す小さなラムダ（下で2回使うため関数化する）
	auto findUnassigned = [this]() -> int {
		for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
			if (m_slots[i].kind == PaletteSlotKind::Unassigned) {
				return i;
			}
		}
		return -1;
		};

	int freeSlot = findUnassigned();

	if (freeSlot == -1) {
		//空きが無ければ、使用数0かつ回収してよい（Undo/Redoの履歴にも無い）枠をすべて未使用へ戻してから、
		//もう一度探す
		for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
			if (m_slots[i].kind == PaletteSlotKind::Unassigned) {
				continue; //既に空いている枠は対象外
			}
			bool isUnused = (usage[i] == 0);
			if (isUnused && canReclaim(i)) {
				m_slots[i] = PaletteSlot{}; //回収＝未使用に戻す
			}
		}
		freeSlot = findUnassigned();
	}

	if (freeSlot == -1) {
		//それでも空きが無ければ、119種類を使い切っている＝失敗
		return -1;
	}

	//見つかった枠へ、実際に画像を割り当てる
	PaletteSlot& slot = m_slots[freeSlot];
	slot.kind = ref.isBuiltIn ? PaletteSlotKind::BuiltIn : PaletteSlotKind::External;
	slot.assetID = ref.isBuiltIn ? 0 : ref.assetID;
	slot.originHash = originHash;
	slot.displayName = displayName;

	return freeSlot;
}

void PaletteAssetTable::CountUsage(const std::vector<int>& cells, std::array<int, PALETTE_SLOT_ARRAY_SIZE>& outUsage) const {

	outUsage.fill(0);

	for (int value : cells) {
		//値が1〜119の範囲外（空白の0・ギミックの占有マーカー-1・ギミックの枠120〜123等）は数えない
		if (value >= PALETTE_SLOT_MIN && value <= PALETTE_SLOT_MAX) {
			outUsage[value]++;
		}
	}
}

void PaletteAssetTable::BuildFrameInfo(
	const ExternalTextureManager& textures,
	ID3D11ShaderResourceView* builtinSrv,
	ID3D11ShaderResourceView* missingSrv,
	std::array<SlotFrameInfo, PALETTE_SLOT_ARRAY_SIZE>& out) const {

	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {

		SlotFrameInfo info;
		const PaletteSlot& slot = m_slots[i];

		if (slot.kind == PaletteSlotKind::BuiltIn) {
			info.srv = builtinSrv;
			info.isBuiltIn = true;
			info.isMissing = false;
			//内蔵：外接矩形・透過・ピボットに既定値を入れて呼ぶ（共通事項2-3・M2-3）。標準ブロックは常に1マスいっぱい
			info.shape = CalcBlockShape(BlockShapeInput{});
		}
		else if (slot.kind == PaletteSlotKind::External) {

			const ExternalTextureEntry* entry = textures.FindEntry(slot.assetID);

			if (entry != nullptr) {
				info.srv = entry->srv.Get();
				info.isBuiltIn = false;
				info.isMissing = false;

				//第11週-M4：ピボット・透過・外接矩形は、1件分の情報から本物の値を入れる（M4-12・不28）
				info.shape = CalcBlockShape(MakeShapeInput(*entry));
			}
			else {
				//見つからない（1件分の情報が無い）：欠損扱い。第11週-M5（M5-10）：欠損用の画像（マゼンタ・黒の市松模様）で描く
				info.srv = missingSrv;
				info.isBuiltIn = false;
				info.isMissing = true;
				info.shape = CalcBlockShape(BlockShapeInput{});
			}
		}
		else {
			//未使用：欠損扱い（同上。欠損用の画像で描く）
			info.srv = missingSrv;
			info.isBuiltIn = false;
			info.isMissing = true;
			info.shape = CalcBlockShape(BlockShapeInput{});
		}

		out[i] = info;
	}
}

//========================================================================
//第11週-M5：セーブデータの記録との相互変換（M5-5・M5-7）
//========================================================================

std::vector<PaletteAssetFileRecord> PaletteAssetTable::BuildFileRecords(const std::array<int, PALETTE_SLOT_ARRAY_SIZE>& usage) const {

	std::vector<PaletteAssetFileRecord> records;

	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {

		const PaletteSlot& slot = m_slots[i];

		//未使用の枠は書かない。使用数が0の枠（割り当て済みだがマスに無い）も書かない（M5-5）
		if (slot.kind == PaletteSlotKind::Unassigned || usage[i] <= 0) {
			continue;
		}

		PaletteAssetFileRecord record;
		record.slotIndex = i;
		record.kind = static_cast<int32_t>(slot.kind);
		record.assetID = slot.assetID;
		record.originHash = slot.originHash;
		CopyDisplayNameToRecord(slot.displayName, record.displayName);

		records.push_back(record);
	}

	return records;
}

void PaletteAssetTable::BuildFromLoad(int saveDataVersion, const std::vector<PaletteAssetFileRecord>& records, const std::vector<int>& cells) {

	//まず全枠を未使用にする（1番も含めて。内蔵にするかは下で決める）
	for (auto& slot : m_slots) {
		slot = PaletteSlot{};
	}

	//----------------------------------------
	//版が4未満：対応表がファイルに無い。マスで使われている枠をすべて内蔵にする
	//----------------------------------------
	if (saveDataVersion < 4) {

		std::array<int, PALETTE_SLOT_ARRAY_SIZE> usage{};
		CountUsage(cells, usage);

		int builtInCount = 0;
		for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
			if (usage[i] > 0) {
				m_slots[i].kind = PaletteSlotKind::BuiltIn;
				m_slots[i].assetID = 0;
				m_slots[i].originHash = 0;
				m_slots[i].displayName = "標準ブロック（内蔵）";
				builtInCount++;
			}
		}

		//1つも無ければ新規ステージと同じ（1番だけ内蔵）
		if (builtInCount == 0) {
			ResetForNewStage();
		}

		ConsoleLogger::LogF("[PaletteAssetTable] v{}のセーブデータのため、使われている{}枠をすべて内蔵として組み立てました", saveDataVersion, builtInCount);
		return;
	}

	//----------------------------------------
	//版が4以上：記録から作る
	//----------------------------------------
	std::unordered_set<int> seenSlots; //同じ枠番号が2回目以降に出てきたかを見る
	int accepted = 0;
	int rejected = 0;

	for (const PaletteAssetFileRecord& record : records) {

		const std::string name = RecordNameToString(record.displayName);

		//枠番号が1〜119でない
		if (record.slotIndex < PALETTE_SLOT_MIN || PALETTE_SLOT_MAX < record.slotIndex) {
			ConsoleLogger::LogF("[PaletteAssetTable] 対応表の記録を捨てました（枠番号が範囲外：{}）：{}", record.slotIndex, name);
			rejected++;
			continue;
		}

		//状態が内蔵・外部でない
		if (record.kind != static_cast<int32_t>(PaletteSlotKind::BuiltIn) && record.kind != static_cast<int32_t>(PaletteSlotKind::External)) {
			ConsoleLogger::LogF("[PaletteAssetTable] 対応表の記録を捨てました（状態が不正：{}）：枠{} {}", record.kind, record.slotIndex, name);
			rejected++;
			continue;
		}

		//同じ枠番号の2回目以降
		//C++20の補足：unordered_set::insert()は「入れられたか」をpairの2つ目（bool）で返す。falseなら既に入っていた
		if (!seenSlots.insert(record.slotIndex).second) {
			ConsoleLogger::LogF("[PaletteAssetTable] 対応表の記録を捨てました（枠番号の重複：{}）：{}", record.slotIndex, name);
			rejected++;
			continue;
		}

		PaletteSlot& slot = m_slots[record.slotIndex];
		slot.kind = static_cast<PaletteSlotKind>(record.kind);
		slot.assetID = (slot.kind == PaletteSlotKind::External) ? record.assetID : 0;
		slot.originHash = (slot.kind == PaletteSlotKind::External) ? record.originHash : 0;
		slot.displayName = name;
		accepted++;
	}

	//マスが「未使用」の枠を指している件数を数える（そのままにする＝描画時に欠損表示。M5-7の7）
	std::array<int, PALETTE_SLOT_ARRAY_SIZE> usage{};
	CountUsage(cells, usage);

	int unassignedCellCount = 0;
	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {
		if (usage[i] > 0 && m_slots[i].kind == PaletteSlotKind::Unassigned) {
			unassignedCellCount += usage[i];
		}
	}

	ConsoleLogger::LogF("[PaletteAssetTable] 対応表を組み立てました：採用{}件／捨てた{}件／未使用の枠を指すマス{}個", accepted, rejected, unassignedCellCount);
}

//========================================================================
//第11週-M5（M5-8）：対応表の引き直し
//========================================================================

ResolveReport PaletteAssetTable::ResolveAll(const ExternalTextureManager& textures) {

	ResolveReport report;

	//全件の走査に使う並び順リスト（displayName順の登録済みID）
	const std::vector<uint32_t>& sortedIDs = textures.GetSortedIDs();

	for (int i = PALETTE_SLOT_MIN; i <= PALETTE_SLOT_MAX; ++i) {

		PaletteSlot& slot = m_slots[i];

		//外部の枠だけが対象（内蔵・未使用は引き直すものが無い）
		if (slot.kind != PaletteSlotKind::External) {
			continue;
		}

		//当たったときに枠を更新する小さなラムダ（4段のどこで当たっても同じ処理になるようまとめる）
		//C++20の補足：[&]は「外側の変数をすべて参照で使う」という指定。slot・report・iをそのまま触れる
		auto rebindTo = [&](const ExternalTextureEntry& entry, uint32_t newID, const char* stageName) {
			if (slot.assetID != newID) {
				ConsoleLogger::LogF("[PaletteAssetTable] 枠{}を付け替えました（{}）：ID {} → {}：{}", i, stageName, slot.assetID, newID, entry.displayName);
				report.rebound.push_back(ResolveRebind{ .oldID = slot.assetID, .newID = newID, .displayName = entry.displayName });
			}
			slot.assetID = newID;
			slot.displayName = entry.displayName;
			slot.originHash = entry.originHash;
			};

		//1. IDで1件分の情報が見つかり、isMissingでない
		const ExternalTextureEntry* byID = textures.FindEntry(slot.assetID);
		if (byID != nullptr && !byID->isMissing) {
			rebindTo(*byID, slot.assetID, "ID一致");
			continue;
		}

		//2. originHashが一致し、isMissingでないものが、ちょうど1件
		//（originHashが0のときは「不明」扱いで飛ばす。0同士の偶然の一致で付け替えないため）
		if (slot.originHash != 0) {
			const ExternalTextureEntry* hit = nullptr;
			uint32_t hitID = 0;
			int hitCount = 0;
			for (uint32_t id : sortedIDs) {
				const ExternalTextureEntry* entry = textures.FindEntry(id);
				if (entry != nullptr && !entry->isMissing && entry->originHash == slot.originHash) {
					hit = entry;
					hitID = id;
					hitCount++;
				}
			}
			if (hitCount == 1) {
				rebindTo(*hit, hitID, "originHash一致");
				continue;
			}
			//2件以上なら次の段へ（つまずきやすい点：「ちょうど1件」のときだけ付け替える）
		}

		//3. 表示名が完全に一致し、isMissingでないもの（表示名＝相対パスは一意なので、件数は数えなくてよい）
		{
			bool found = false;
			for (uint32_t id : sortedIDs) {
				const ExternalTextureEntry* entry = textures.FindEntry(id);
				if (entry != nullptr && !entry->isMissing && entry->displayName == slot.displayName) {
					rebindTo(*entry, id, "表示名一致");
					found = true;
					break;
				}
			}
			if (found) {
				continue;
			}
		}

		//4. ファイル名（表示名の最後の区切りより後ろ）が一致し、isMissingでないものが、ちょうど1件（2件以上なら「曖昧」）
		{
			const std::string targetFileName = ExtractFileName(slot.displayName);
			const ExternalTextureEntry* hit = nullptr;
			uint32_t hitID = 0;
			int hitCount = 0;
			for (uint32_t id : sortedIDs) {
				const ExternalTextureEntry* entry = textures.FindEntry(id);
				if (entry != nullptr && !entry->isMissing && ExtractFileName(entry->displayName) == targetFileName) {
					hit = entry;
					hitID = id;
					hitCount++;
				}
			}
			if (hitCount == 1) {
				rebindTo(*hit, hitID, "ファイル名一致");
				continue;
			}
			if (hitCount >= 2) {
				ConsoleLogger::LogF("[PaletteAssetTable] 枠{}は同じファイル名の候補が{}件あり、付け替えられませんでした：{}", i, hitCount, slot.displayName);
				report.ambiguous.push_back(slot.displayName);
				continue;
			}
		}

		//どれにも当たらない：IDで1件分の情報がある（isMissing。SRVは残っている）ならそのまま、無ければ「見つからない」
		if (byID == nullptr) {
			ConsoleLogger::LogF("[PaletteAssetTable] 枠{}の画像が見つかりません（マゼンタで表示）：{}", i, slot.displayName);
			report.notFound.push_back(slot.displayName);
		}
		//記録（枠）は消さない
	}

	return report;
}

void PaletteAssetTable::ShowResolveToasts(const ResolveReport& report, bool showSuccessToast) {

	//成功系：付け替えがあれば1つにまとめて出す
	if (showSuccessToast && !report.rebound.empty()) {
		ToastNotification::ShowSuccess("画像の紐付けを更新しました（付け替え" + std::to_string(report.rebound.size()) + "件）");
	}

	//失敗系：理由ごとに1つずつ（先頭の名前＋他○件）
	if (!report.notFound.empty()) {
		ToastNotification::ShowFailure(BuildNamesMessage("見つからない画像があります：", report.notFound, "（マゼンタで表示中）"));
	}
	if (!report.ambiguous.empty()) {
		ToastNotification::ShowFailure(BuildNamesMessage("同じ名前の候補が複数あり、付け替えられませんでした：", report.ambiguous, ""));
	}
}

const PaletteSlot* PaletteAssetTable::GetSlot(int slotIndex) const {
	if (slotIndex < PALETTE_SLOT_MIN || slotIndex > PALETTE_SLOT_MAX) {
		return nullptr;
	}
	return &m_slots[slotIndex];
}

//第11週-M4（M4-12）：1件分の情報から、BlockShapeInputを組み立てる、たった1つの関数
//M2のフレーム情報・M3のプレビュー・画像の設定ウィンドウのプレビューは、必ずこれを通すこと
BlockShapeInput MakeShapeInput(const ExternalTextureEntry& entry) {

	BlockShapeInput input;

	input.imageWidth = entry.imageWidth;
	input.imageHeight = entry.imageHeight;

	input.hasOpaqueBounds = entry.hasOpaqueBounds;
	input.opaqueMinX = entry.opaqueMinX;
	input.opaqueMinY = entry.opaqueMinY;
	input.opaqueMaxX = entry.opaqueMaxX;
	input.opaqueMaxY = entry.opaqueMaxY;

	input.hasTransparency = entry.hasTransparency;

	input.pivot = static_cast<PivotAnchor>(entry.pivotAnchor);
	input.pivotOffsetX = entry.pivotOffsetX;
	input.pivotOffsetY = entry.pivotOffsetY;

	return input;
}
