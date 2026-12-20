#include "../../headerFolder/mainHeader/BoneSkeleton.h"
#include "../../headerFolder/mainHeader/BoneMotion.h"     //【骨アニメ-2】動き（キー）・R_ を外す・補間
#include "../../headerFolder/mainHeader/RootGameData.h"   //RootGameData::camera（カメラ行列・見下ろし角度）
#include "../../headerFolder/System/Renderer.h"           //デバイス・定数バッファ・投影・カリング
#include "../../headerFolder/System/Texture.h"            //TryLoadTextureFromFile()（不透明な部分の外接矩形も求める。第11週-M4）
#include "../../headerFolder/System/ConsoleLogger.h"      //ログはコンソールへ
#include "../../headerFolder/System/PsdReader.h"          //【骨アニメ-1.5】PSD のレイヤーを読む
#include "../../headerFolder/System/constantFile.h"       //【骨アニメ-5】ORTHO_NEAR_Z・ORTHO_FAR_Z（原寸の描画先の正射影）
#include <climits>    //【骨アニメ-1.5】INT_MAX
#include <cstring>    //【PSD の確認】std::strlen

#include <algorithm>  //【骨アニメ-2】std::sort・std::clamp（表示順の入れ直し）
#include <cmath>
#include <filesystem> //ファイルの有無・フォルダの組み立て
#include <fstream>    //JSON を丸ごと読む
#include <iterator>   //std::istreambuf_iterator

//JSON の読み込みは nlohmann/json（AL-7 のアニメーションファイルと同じ）
#include <nlohmann/json.hpp>

namespace {
	//骨の JSON の置き場所
	constexpr const char* kBoneFolder = "asset/bin/data/Animation/Bone/";

	//絵を探す予備の場所（JSON の images で見つからない時）
	constexpr const char* kBoneImageFolder = "asset/image/Characters_Folder/Bone/";

	//度 → ラジアン
	constexpr float kDegToRad = 3.14159265358979f / 180.0f;
	inline float CosDeg(float deg) { return std::cos(deg * kDegToRad); }
	inline float SinDeg(float deg) { return std::sin(deg * kDegToRad); }

	//nlohmann の値を、無ければ既定値で読む（Spine の書き出しは既定値の項目を省く）
	float ReadFloat(const nlohmann::json& j, const char* key, float defaultValue)
	{
		const auto it = j.find(key);
		if (it == j.end() || !it->is_number()) return defaultValue;
		return it->get<float>();
	}
	std::string ReadString(const nlohmann::json& j, const char* key, const std::string& defaultValue = "")
	{
		const auto it = j.find(key);
		if (it == j.end() || !it->is_string()) return defaultValue;
		return it->get<std::string>();
	}

	//受け継ぎの設定の文字列 → 列挙（Spine 4.2 以降は "inherit"、それより前は "transform"）
	BoneInherit ParseInherit(const std::string& text, const std::string& boneName)
	{
		if (text.empty() || text == "normal") return BoneInherit::Normal;
		if (text == "onlyTranslation") return BoneInherit::OnlyTranslation;
		if (text == "noRotationOrReflection") return BoneInherit::NoRotationOrReflection;
		if (text == "noScale") return BoneInherit::NoScale;
		if (text == "noScaleOrReflection") return BoneInherit::NoScaleOrReflection;
		ConsoleLogger::LogF("[Bone] unknown inherit \"{}\" on bone {} (normal is used)", text, boneName);
		return BoneInherit::Normal;
	}
}

//--------------------------------------------------------------------------------------
// 読み込み
//--------------------------------------------------------------------------------------
bool BoneSkeleton::Load(const std::string& charaKey)
{
	//前のものは手放す
	Release();
	m_charaKey = charaKey;

	//【骨アニメ-1.5】<キャラ名>.psd があれば、Spine の書き出しより先に、PSD から組み立てる
	const std::string psdPath = std::string(kBoneFolder) + charaKey + ".psd";
	if (std::filesystem::exists(psdPath)) {
		if (LoadFromPsd(psdPath, charaKey) && CreateQuad()) {
			FindBorrowPairs();
			for (const BoneSetup& b : m_asIs.bones) if (b.swayGain > 0.0f) m_hasSwayBones = true; //【骨アニメ-3c】揺れる骨があるか
			m_loaded = true;
			ConsoleLogger::LogF("[Bone] {}: loaded from PSD ({} bones, {} slots, {} images)", charaKey, m_asIs.bones.size(), m_asIs.slots.size(), m_images.size());
			return true;
		}
		//PSD が読めなければ、Spine の書き出しを試す
		ConsoleLogger::LogF("[Bone] {}: PSD could not be used. trying Spine export", charaKey);
		Release();
		m_charaKey = charaKey;
	}

	//絵のまま（必須）
	const std::string rightPath = std::string(kBoneFolder) + charaKey + "_Setup.json";
	if (!std::filesystem::exists(rightPath)) {
		//骨アニメの書き出しが無い子は正常（今まで通りの描き方）。ログは出さない
		return false;
	}
	if (!LoadSetup(rightPath, charaKey, m_asIs)) {
		Release();
		return false;
	}

	//反転（無ければ絵のままを使う。ファイル名の Left は昔の名残）
	const std::string leftPath = std::string(kBoneFolder) + charaKey + "_SetupLeft.json";
	if (std::filesystem::exists(leftPath)) {
		m_hasMirror = LoadSetup(leftPath, charaKey, m_mirror);
	}
	if (!m_hasMirror) {
		ConsoleLogger::LogF("[Bone] {}: left setup not found or broken. right setup is used for both", charaKey);
	}

	//板を用意する
	if (!CreateQuad()) {
		Release();
		return false;
	}

	//【骨アニメ-2】片側だけの子の「借りる組」を見つける
	FindBorrowPairs();

	m_loaded = true;
	ConsoleLogger::LogF("[Bone] {}: loaded ({} bones, {} slots, {} images, {} borrow pairs)", charaKey, m_asIs.bones.size(), m_asIs.slots.size(), m_images.size(), m_borrow.size());
	return true;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.5】PSD から骨組みを組み立てる
//--------------------------------------------------------------------------------------
bool BoneSkeleton::LoadFromPsd(const std::string& psdPath, const std::string& charaKey)
{
	int canvasW = 0, canvasH = 0;
	std::vector<PsdLayer> layers; //上（手前）から順
	if (!LoadPsdLayers(psdPath, canvasW, canvasH, layers)) return false;

	//レイヤー名の後ろの印 " [..]"（EDGE3 の目印。例："origin [origin]"・"RootLine [ignore]"）を外した名前
	auto baseName = [](const std::string& name) {
		const std::size_t bracket = name.find(" [");
		return (bracket == std::string::npos) ? name : name.substr(0, bracket);
	};

	//目印のレイヤー（パーツではない）
	auto isMarker = [&](const std::string& name) { const std::string b = baseName(name); return b == "origin" || b == "RootLine"; };

	//足元：origin のレイヤーの不透明な点の真ん中（無ければキャンバスの下の真ん中）
	float footX = canvasW * 0.5f, footY = static_cast<float>(canvasH);
	bool footFound = false;
	for (const PsdLayer& L : layers) {
		if (baseName(L.name) != "origin") continue;
		int minX = INT_MAX, minY = INT_MAX, maxX = -1, maxY = -1;
		for (int y = 0; y < L.height; ++y) for (int x = 0; x < L.width; ++x) {
			if (L.rgba[(static_cast<std::size_t>(y) * L.width + x) * 4 + 3] >= 128) {
				minX = (std::min)(minX, x); minY = (std::min)(minY, y); maxX = (std::max)(maxX, x); maxY = (std::max)(maxY, y);
			}
		}
		if (maxX >= 0) {
			footX = L.left + (minX + maxX + 1) * 0.5f;
			footY = L.top + (minY + maxY + 1) * 0.5f;
			footFound = true;
		}
	}
	if (!footFound) ConsoleLogger::LogF("[Bone] {}: origin layer not found in PSD. bottom center is used as the foot", charaKey);

	//【骨アニメ-5】足元の端数（origin が1点なら 0.5）。原寸の描画先で、パーツの縁を点の境目にそろえるのに使う
	m_pixelSnapX = footX - std::floor(footX);
	m_pixelSnapY = footY - std::floor(footY);

	//【PSD の確認】キャンバス・足元
	m_psdReport = PsdReport{};
	m_psdReport.fromPsd = true;
	m_psdReport.canvasWidth = canvasW;
	m_psdReport.canvasHeight = canvasH;
	m_psdReport.footFound = footFound;
	m_psdReport.footX = footX;
	m_psdReport.footY = footY;

	//【PSD の確認】決まりの形「NN-NN_名前」か（R_ を外した形で見る）
	auto isWellNamed = [](const std::string& n) {
		auto digit = [](char c) { return c >= '0' && c <= '9'; };
		return n.size() > 6 && digit(n[0]) && digit(n[1]) && n[2] == '-' && digit(n[3]) && digit(n[4]) && n[5] == '_';
	};

	//----- 絵のまま（基準＝左向き）：骨は root だけ。枠は「R_ を外した名前」ごとに1つ（描く順番＝PSD の下から上） -----
	BoneSkeletonSetup right;
	BoneSetup root{};
	root.name = "root";
	right.bones.push_back(root);
	right.boneByName["root"] = 0;

	//R_ の絵（反転の側＝ゲームで右向きの時に差し替える）：枠の番号 → 絵の番号
	std::unordered_map<int, int> mirrorRegion;

	//【骨アニメ-1.5】絵の番号 → 枠の番号（骨に付け替える時に、絵がどの枠＝どの骨のものかを知るため）
	std::vector<int> regionSlot;

	//【骨アニメ-1.5】空の R_ レイヤー（何も描いていない）＝「反転の側で、この枠を消す」の印（R_ を外した名前）
	//例：01-90R__weapon_front を空で置くと、反転の側（ゲームで右向き）では手前の手の杖が消える（奥の手に持ち替える子など）
	//★PSD は下から順に読むので、R_ が元の絵より先に来ることがある。枠ができてから最後にまとめて当てる★
	std::vector<std::string> hideOnLeft;

	//【口パク・まばたき】R_ の差分（反転の側で、同じ差分名の絵をこちらに差し替える）
	std::vector<PsdMirrorVariant> mirrorVariants;

	for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
		const PsdLayer& L = *it;
		if (isMarker(L.name)) continue;

		//【口パク・まばたき】差分の絵："@" の後ろが差分名（例：05-30_mouth@open・05-20R__eye_Front@close）
		//"@" の前が同じなら同じ枠の別の絵になり、ふだんは出ない（会話の口パク・まばたき、絵の差し替えキーで出す）
		const std::size_t at = L.name.find('@');
		const std::string layerBase = (at == std::string::npos) ? L.name : L.name.substr(0, at);
		const std::string variant = (at == std::string::npos) ? std::string() : L.name.substr(at + 1);

		//空の R_ レイヤー（大きさ0・または完全に透明）は、反転の側で消す印として覚えるだけ
		const bool layerIsMirror = (StripMirrorMark(layerBase) != layerBase);
		bool empty = (L.width <= 0 || L.height <= 0);
		if (!empty) {
			empty = true;
			for (std::size_t i = 3; i < L.rgba.size(); i += 4) if (L.rgba[i] >= 128) { empty = false; break; }
		}
		//【PSD の確認】名前の形・差分
		if (!isWellNamed(StripMirrorMark(layerBase))) m_psdReport.oddNames.push_back(L.name);
		if (!variant.empty() && !empty) m_psdReport.variants.push_back(L.name);

		if (empty) {
			if (layerIsMirror && variant.empty()) hideOnLeft.push_back(StripMirrorMark(layerBase));
			else m_psdReport.emptyLayers.push_back(L.name); //【PSD の確認】R_ 以外の空のレイヤー（使われない）
			continue; //空のレイヤーは、使わない枠として作らない（空の差分も使わない）
		}

		//絵を作る
		const int image = AddImageFromRgba(L.name, L.width, L.height, L.rgba);
		if (image < 0 || !m_images[image].hasOpaque) continue;

		//枠：R_ を外した名前でまとめる（R_ の絵は同じ枠の別の絵）。差分は "@" の前の名前の枠に入る
		const std::string key = StripMirrorMark(layerBase);
		const bool isMirror = (key != layerBase);
		const std::string attachKey = variant.empty() ? key : (key + "@" + variant); //絵の差し替えキーで指す名前
		int slot = -1;
		const auto s = right.slotByKey.find(key);
		if (s == right.slotByKey.end()) {
			BoneSlot newSlot{};
			newSlot.name = key;
			newSlot.bone = 0; //今は全部 root に付ける（骨を作って付け替えるのは次の段階）
			slot = static_cast<int>(right.slots.size());
			right.slots.push_back(newSlot);
			right.slotByKey[key] = slot;
			right.slotAttachments.emplace_back();
		}
		else {
			slot = s->second;
		}

		//絵の置き方：キャンバスの位置を、足元から見た位置（上が＋）に直す
		BoneRegion r{};
		r.name = L.name;
		r.image = image;
		r.width = static_cast<float>(L.width);
		r.height = static_cast<float>(L.height);
		r.x = (L.left + L.width * 0.5f) - footX;
		r.y = footY - (L.top + L.height * 0.5f);
		const int regionIndex = static_cast<int>(right.regions.size());
		right.regions.push_back(r);
		regionSlot.push_back(slot);

		if (!variant.empty()) {
			//【口パク・まばたき】差分：ふだんは出さない。右向きの表に足す（R_ の差分は左向きの表で差し替える）
			if (isMirror) mirrorVariants.push_back({ slot, attachKey, regionIndex });
			else right.slotAttachments[slot][attachKey] = regionIndex;
		}
		else if (isMirror) {
			mirrorRegion[slot] = regionIndex;
		}
		else {
			right.slots[slot].region = regionIndex;
			right.slotAttachments[slot][key] = regionIndex; //絵の差し替えキーは R_ を外した名前で指す
		}
	}

	//【PSD の確認】パーツの数・口パクとまばたきの差分
	m_psdReport.partCount = static_cast<int>(right.slots.size());
	m_psdReport.mirrorCount = static_cast<int>(mirrorRegion.size());
	for (std::size_t s = 0; s < right.slots.size(); ++s) {
		const std::string& name = right.slots[s].name;
		auto endsWith = [&](const char* suffix) { const std::size_t n = std::strlen(suffix); return name.size() >= n && name.compare(name.size() - n, n, suffix) == 0; };
		const char* need = nullptr;
		if (endsWith("_mouth")) need = "@open";
		else if (endsWith("_eye_Front") || endsWith("_eye_Back")) need = "@close";
		if (need != nullptr && !right.slotAttachments[s].contains(name + need)) {
			m_psdReport.faceHints.push_back(name + need + " がありません（" + (std::string(need) == "@open" ? "口パクしない" : "目を縦につぶす仮のまばたきになる") + "）");
		}
	}

	//【骨アニメ-1.6】骨に付け替える前の状態を、組み立ての元として覚える（関節を手直しした時に、ここから組み直す）
	m_psdBase = std::move(right);
	m_psdRegionSlot = std::move(regionSlot);
	m_psdMirrorRegion = std::move(mirrorRegion);
	m_psdHideOnMirror = std::move(hideOnLeft);
	m_psdMirrorVariants = std::move(mirrorVariants);
	m_fromPsd = true;

	//【骨アニメ-1.6】関節の手直し（<キャラ名>_Rig.json）を読み、テンプレートの骨に付け替えて、左向きも作る
	LoadRigOverrides();
	RebuildFromPsdBase(true);

	ConsoleLogger::LogF("[Bone] {}: PSD {}x{}, foot ({}, {}), {} parts, {} mirror parts", charaKey, canvasW, canvasH, footX, footY, m_asIs.slots.size(), m_psdMirrorRegion.size());
	return !m_asIs.slots.empty();
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.6】組み立ての元から、手直しを当てて骨組みを作り直す
//--------------------------------------------------------------------------------------
void BoneSkeleton::RebuildFromPsdBase(bool log)
{
	if (!m_fromPsd) return;
	m_rigLog = log;

	//【骨アニメ-1.5】テンプレートから骨を作り、パーツを骨に付け替える（見た目は変わらない）
	BoneSkeletonSetup right = m_psdBase;
	ApplyTemplateRig(right, m_psdRegionSlot, m_charaKey);

	//----- 反転の側：全体を反転（root の横の大きさ −1）し、R_ の絵があればそれに差し替える -----
	//【絵の基準の向き】絵は左向きで描くので、反転の側＝ゲームで右を向いた時（どちらを使うかは GetSetup() が決める）
	BoneSkeletonSetup left = right;
	left.bones[0].scaleX = -1.0f;
	for (const auto& [slot, regionIndex] : m_psdMirrorRegion) {
		left.slots[slot].region = regionIndex;
		left.slotAttachments[slot][left.slots[slot].name] = regionIndex;
	}
	//【口パク・まばたき】R_ の差分（例：05-20R__eye_Front@close）は、反転の側の同じ差分名を差し替える
	for (const PsdMirrorVariant& v : m_psdMirrorVariants) {
		left.slotAttachments[static_cast<size_t>(v.slot)][v.attachKey] = v.region;
	}

	//【骨アニメ-1.5】空の R_ レイヤーがある枠は、反転の側で消す（中身のある R_ があれば、そちらが優先＝ここには来ない）
	for (const std::string& key : m_psdHideOnMirror) {
		const auto s = left.slotByKey.find(key);
		if (s == left.slotByKey.end()) continue; //元の絵も無い（両方空）なら何もしない
		if (m_psdMirrorRegion.contains(s->second)) continue;
		left.slots[s->second].region = -1;
		if (log) ConsoleLogger::LogF("[Bone] {}: {} is hidden on the mirrored side = facing right (empty R_ layer)", m_charaKey, key);
	}

	m_asIs = std::move(right);
	m_mirror = std::move(left);
	m_hasMirror = true;
	m_rigLog = true;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.6】関節の手直し
//--------------------------------------------------------------------------------------
namespace {
	//手直しのファイル：asset/bin/data/Animation/Bone/<キャラ名>_Rig.json
	std::string RigPath(const std::string& charaKey) { return std::string(kBoneFolder) + charaKey + "_Rig.json"; }
}

void BoneSkeleton::SetRigJointPosition(const std::string& boneName, float x, float y)
{
	if (!IsRigEditable() || boneName == "root") return; //root は足元（動かさない）
	RigJoint& j = m_rigOverride[boneName];
	j.x = x; j.y = y; j.posOverridden = true;
	RebuildFromPsdBase(false);
}

void BoneSkeleton::SetRigJointAngle(const std::string& boneName, float angle)
{
	if (!IsRigEditable() || boneName == "root") return;
	RigJoint& j = m_rigOverride[boneName];
	j.angle = angle; j.angleOverridden = true;
	RebuildFromPsdBase(false);
}

void BoneSkeleton::ClearRigJoint(const std::string& boneName)
{
	if (!IsRigEditable()) return;
	m_rigOverride.erase(boneName);
	RebuildFromPsdBase(false);
}

void BoneSkeleton::ClearAllRigJoints()
{
	if (!IsRigEditable()) return;
	m_rigOverride.clear();
	RebuildFromPsdBase(false);
}

void BoneSkeleton::LoadRigOverrides()
{
	m_rigOverride.clear();
	std::ifstream file(RigPath(m_charaKey), std::ios::binary);
	if (!file) return; //手直しが無いのは正常（推し量った値のまま）
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
	if (root.is_discarded() || !root.contains("joints") || !root["joints"].is_object()) {
		ConsoleLogger::LogF("[Bone] {}: broken rig file ({}). ignored", m_charaKey, RigPath(m_charaKey));
		return;
	}
	//例：{ "joints": { "arm_front_upper": { "x": 12, "y": 150 }, "head": { "x": 0, "y": 190, "angle": 90 } } }
	//x・y が両方あれば位置、angle があれば向きを上書きする
	for (const auto& [name, jj] : root["joints"].items()) {
		if (!jj.is_object()) continue;
		RigJoint j{};
		if (jj.contains("x") && jj.contains("y")) { j.x = ReadFloat(jj, "x", 0.0f); j.y = ReadFloat(jj, "y", 0.0f); j.posOverridden = true; }
		if (jj.contains("angle")) { j.angle = ReadFloat(jj, "angle", 0.0f); j.angleOverridden = true; }
		if (j.posOverridden || j.angleOverridden) m_rigOverride[name] = j;
	}
	ConsoleLogger::LogF("[Bone] {}: rig file loaded ({} joints adjusted)", m_charaKey, m_rigOverride.size());
}

bool BoneSkeleton::SaveRig() const
{
	if (!IsRigEditable()) return false;
	const std::string path = RigPath(m_charaKey);

	//手直しが無ければファイルを消す（推し量った値のままに戻す）
	if (m_rigOverride.empty()) {
		std::error_code ec;
		std::filesystem::remove(path, ec);
		ConsoleLogger::LogF("[Bone] {}: no adjusted joints. rig file removed", m_charaKey);
		return true;
	}

	//骨の並び（テンプレートの順）で書く（差分が読みやすいように）
	nlohmann::ordered_json joints = nlohmann::ordered_json::object();
	for (const BoneSetup& b : m_asIs.bones) {
		const auto it = m_rigOverride.find(b.name);
		if (it == m_rigOverride.end()) continue;
		nlohmann::ordered_json jj = nlohmann::ordered_json::object();
		if (it->second.posOverridden) { jj["x"] = std::round(it->second.x * 10.0f) / 10.0f; jj["y"] = std::round(it->second.y * 10.0f) / 10.0f; }
		if (it->second.angleOverridden) jj["angle"] = std::round(it->second.angle * 10.0f) / 10.0f;
		joints[b.name] = jj;
	}
	nlohmann::ordered_json root = nlohmann::ordered_json::object();
	root["joints"] = joints;

	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	if (!file) { ConsoleLogger::LogF("[Bone] {}: could not write {}", m_charaKey, path); return false; }
	file << root.dump(2);
	ConsoleLogger::LogF("[Bone] {}: rig saved ({} joints) -> {}", m_charaKey, joints.size(), path);
	return true;
}

void BoneSkeleton::ReloadRig()
{
	if (!IsRigEditable()) return;
	LoadRigOverrides();
	RebuildFromPsdBase(false);
}

bool BoneSkeleton::FootToScreen(float footX, float footY, float screenWidth, float screenHeight, bool facingRight, float& outX, float& outY) const
{
	if (!m_loaded || !m_hasLastDraw) return false;
	//facingRight が false の時は x を反転してから、最後に描いた時の置き方で画面へ
	//（判定の4点＝ゲームの向き、関節＝IsDrawnAsIs() を渡す。置き方の行列は反転を含まない）
	const float x = facingRight ? footX : -footX;
	const DirectX::XMMATRIX placeViewProj = DirectX::XMLoadFloat4x4(&m_lastPlaceViewProj);
	const DirectX::XMVECTOR p = DirectX::XMVector3TransformCoord(DirectX::XMVectorSet(x, footY, 0.0f, 1.0f), placeViewProj);
	outX = (DirectX::XMVectorGetX(p) * 0.5f + 0.5f) * screenWidth;
	outY = (0.5f - DirectX::XMVectorGetY(p) * 0.5f) * screenHeight;
	return true;
}

bool BoneSkeleton::ScreenToFoot(float screenX, float screenY, float screenWidth, float screenHeight, bool facingRight, float& outX, float& outY) const
{
	if (!m_loaded || !m_hasLastDraw || screenWidth <= 0.0f || screenHeight <= 0.0f) return false;
	//画面のピクセル → -1〜1 → 最後に描いた時の「置き方 × カメラ × 投影」の逆で、足元から見た位置へ
	const float nx = screenX / screenWidth * 2.0f - 1.0f;
	const float ny = 1.0f - screenY / screenHeight * 2.0f;
	const DirectX::XMMATRIX placeViewProj = DirectX::XMLoadFloat4x4(&m_lastPlaceViewProj);
	DirectX::XMVECTOR det;
	const DirectX::XMMATRIX inv = DirectX::XMMatrixInverse(&det, placeViewProj);
	if (std::fabs(DirectX::XMVectorGetX(det)) < 1e-12f) return false;
	//【骨アニメ-4】画面の1点を、手前（深さ0）と奥（深さ1）の2点に戻し、その線がキャラの板（足元から見て Z＝0）と交わる所を求める
	//（正射影でも透視投影＝ステージでも同じ式で合う。透視では深さで位置がずれるため、深さ0の1点だけでは合わない）
	const DirectX::XMVECTOR nearP = DirectX::XMVector3TransformCoord(DirectX::XMVectorSet(nx, ny, 0.0f, 1.0f), inv);
	const DirectX::XMVECTOR farP = DirectX::XMVector3TransformCoord(DirectX::XMVectorSet(nx, ny, 1.0f, 1.0f), inv);
	const float z0 = DirectX::XMVectorGetZ(nearP), z1 = DirectX::XMVectorGetZ(farP);
	const float t = (std::fabs(z1 - z0) > 1e-6f) ? (-z0 / (z1 - z0)) : 0.0f;
	const float px = DirectX::XMVectorGetX(nearP) + (DirectX::XMVectorGetX(farP) - DirectX::XMVectorGetX(nearP)) * t;
	const float py = DirectX::XMVectorGetY(nearP) + (DirectX::XMVectorGetY(farP) - DirectX::XMVectorGetY(nearP)) * t;
	//facingRight が false の時は x を反転して返す（FootToScreen() と同じ決まり）
	outX = facingRight ? px : -px;
	outY = py;
	return true;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.5】テンプレートから骨を作り、パーツを骨に付け替える
//--------------------------------------------------------------------------------------
void BoneSkeleton::ApplyTemplateRig(BoneSkeletonSetup& setup, const std::vector<int>& regionSlot, const std::string& charaKey)
{
	//----- ① テンプレートを読む -----
	//【骨アニメ-1.6】中身は1回だけ読んで覚える（関節をドラッグ中は毎フレーム組み直すため）
	const std::string path = std::string(kBoneFolder) + "_Template.json";
	m_rigJoints.clear();
	if (m_templateText.empty()) {
		std::ifstream file(path, std::ios::binary);
		if (!file) {
			ConsoleLogger::LogF("[Bone] {}: template not found ({}). all parts stay on root", charaKey, path);
			return;
		}
		m_templateText.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	}
	const nlohmann::json root = nlohmann::json::parse(m_templateText, nullptr, false);
	if (root.is_discarded() || !root.contains("bones") || !root["bones"].is_array()) {
		ConsoleLogger::LogF("[Bone] {}: broken template ({})", charaKey, path);
		return;
	}

	//----- ② 骨を作る（テンプレートの順＝親が先） -----
	std::vector<BoneSetup> bones;
	std::unordered_map<std::string, int> byName;
	std::vector<bool> growUp;
	for (const auto& jb : root["bones"]) {
		BoneSetup b{};
		b.name = ReadString(jb, "name");
		const std::string parent = ReadString(jb, "parent");
		if (!parent.empty()) {
			const auto it = byName.find(parent);
			if (it == byName.end()) { ConsoleLogger::LogF("[Bone] template: parent {} of {} must come first", parent, b.name); return; }
			b.parent = it->second;
		}
		b.inherit = ParseInherit(ReadString(jb, "inherit"), b.name);
		//【骨アニメ-3c】揺れもの："sway": 1.0（強さだけ）か "sway": { "gain": 1, "stiffness": 250, "damping": 10, "limit": 35 }
		if (const auto sw = jb.find("sway"); sw != jb.end()) {
			if (sw->is_number()) b.swayGain = sw->get<float>();
			else if (sw->is_object()) {
				b.swayGain = ReadFloat(*sw, "gain", 1.0f);
				b.swayStiffness = ReadFloat(*sw, "stiffness", b.swayStiffness);
				b.swayDamping = ReadFloat(*sw, "damping", b.swayDamping);
				b.swayLimit = ReadFloat(*sw, "limit", b.swayLimit);
			}
		}
		byName[b.name] = static_cast<int>(bones.size());
		bones.push_back(b);
		growUp.push_back(ReadString(jb, "grow") == "up");
	}
	if (bones.empty() || bones[0].parent != -1) { ConsoleLogger::LogF("[Bone] template: first bone must be root"); return; }

	//----- ③ 枠を骨に結ぶ（対応表 → 無ければ番号を外した名前 → 無ければ root） -----
	const nlohmann::json slotBones = root.value("slotBones", nlohmann::json::object());
	std::vector<std::string> unbound; //【PSD の確認】骨に付けられなかった枠
	for (BoneSlot& slot : setup.slots) {
		std::string boneName;
		if (slotBones.contains(slot.name) && slotBones[slot.name].is_string()) boneName = slotBones[slot.name].get<std::string>();
		if (boneName.empty() && slot.name.size() > 6 && slot.name[2] == '-' && slot.name[5] == '_') boneName = slot.name.substr(6); //"08-20_arm_front_upper" → "arm_front_upper"
		const auto it = byName.find(boneName);
		if (it != byName.end()) slot.bone = it->second;
		else {
			slot.bone = 0;
			if (m_rigLog) ConsoleLogger::LogF("[Bone] {}: no bone for slot {} (put on root)", charaKey, slot.name);
			unbound.push_back(slot.name); //【PSD の確認】
		}
	}

	//----- ④ 骨ごとに、付くパーツの外接矩形を求める（足元から見た座標・上が＋。右向きの止まった形の絵だけで測る） -----
	struct Box { bool has = false; float left = 0, right = 0, bottom = 0, top = 0; };
	std::vector<Box> boxes(bones.size());
	for (const BoneSlot& slot : setup.slots) {
		if (slot.region < 0) continue;
		const BoneRegion& r = setup.regions[slot.region];
		if (r.image < 0) continue;
		const BoneImage& img = m_images[r.image];
		if (!img.hasOpaque) continue;
		//絵の左上（足元から見た座標）＋ 不透明な範囲
		const float x0 = r.x - r.width * 0.5f, y0 = r.y + r.height * 0.5f;
		const float l = x0 + img.minX, rt = x0 + img.maxX, t = y0 - img.minY, b = y0 - img.maxY;
		Box& box = boxes[slot.bone];
		if (!box.has) { box = { true, l, rt, b, t }; }
		else { box.left = (std::min)(box.left, l); box.right = (std::max)(box.right, rt); box.bottom = (std::min)(box.bottom, b); box.top = (std::max)(box.top, t); }
	}

	//----- ⑤ 骨の根元（画面での位置）と向き（度）を推し量る -----
	//下へ伸びる骨：根元＝矩形の上の真ん中・向き＝下（-90度）／上へ伸びる骨：根元＝矩形の下の真ん中・向き＝上（90度）
	//パーツの無い骨：親と同じ位置・同じ向き（使わない子の骨。描かれないので見た目に関わらない）
	const std::size_t n = bones.size();
	std::vector<float> ox(n, 0.0f), oy(n, 0.0f), angle(n, 0.0f), length(n, 0.0f);
	auto boneIndex = [&](const char* name) { const auto it = byName.find(name); return (it != byName.end()) ? it->second : -1; };
	const int hip = boneIndex("hip"), torso = boneIndex("torso");
	//骨1本分を推し量る（【骨アニメ-1.6】手直しを親から順に当てるため、1本ずつの関数にした）
	auto estimate = [&](std::size_t i) {
		if (i == 0) { ox[i] = 0.0f; oy[i] = 0.0f; angle[i] = 0.0f; return; } //root＝足元
		const int p = bones[i].parent;
		const Box& box = boxes[i];
		if (static_cast<int>(i) == hip) {
			//腰：脚の付け根（太ももの矩形の一番上）の高さ。横は腰のパーツ（無ければ脚）の真ん中
			float legTop = -1e9f, cx = 0.0f; int found = 0;
			for (const char* leg : { "leg_front_upper", "leg_back_upper" }) {
				const int li = boneIndex(leg);
				if (li >= 0 && boxes[li].has) { legTop = (std::max)(legTop, boxes[li].top); cx += (boxes[li].left + boxes[li].right) * 0.5f; ++found; }
			}
			ox[i] = box.has ? (box.left + box.right) * 0.5f : (found ? cx / found : 0.0f);
			oy[i] = found ? legTop : (box.has ? (box.bottom + box.top) * 0.5f : 0.0f);
			angle[i] = 90.0f;
			return;
		}
		if (static_cast<int>(i) == torso && hip >= 0) {
			//胴：腰と同じ所から上へ（胴の矩形の下は上着の裾で、腰より下まであるため）
			ox[i] = ox[hip]; oy[i] = oy[hip]; angle[i] = 90.0f;
			length[i] = box.has ? (box.top - oy[i]) : 0.0f;
			return;
		}
		//武器（weapon_*）：手に握られているので、根元は親（手）のパーツの真ん中。向きは武器の矩形の長い方
		//（武器は長いので「矩形の上の真ん中」にすると、根元が手から遠く離れてしまう）
		const bool isWeapon = (bones[i].name.rfind("weapon_", 0) == 0);
		if (isWeapon && box.has && p >= 0 && boxes[p].has) {
			ox[i] = (boxes[p].left + boxes[p].right) * 0.5f;
			oy[i] = (boxes[p].bottom + boxes[p].top) * 0.5f;
			angle[i] = (box.right - box.left > box.top - box.bottom) ? 0.0f : -90.0f;
			length[i] = (std::max)(box.right - box.left, box.top - box.bottom);
			return;
		}

		if (box.has) {
			const bool up = growUp[i];
			ox[i] = (box.left + box.right) * 0.5f;
			oy[i] = up ? box.bottom : box.top;
			angle[i] = up ? 90.0f : -90.0f;
			length[i] = box.top - box.bottom;
		}
		else {
			ox[i] = ox[p]; oy[i] = oy[p]; angle[i] = angle[p]; length[i] = 0.0f;
		}
	};

	//【骨アニメ-1.6】親から順に推し量り、手直しがあればすぐ上書きする
	//（すぐ上書きするので、親と同じ所に置く骨＝胴・パーツの無い骨は、直した親に付いて来る）
	std::vector<const RigJoint*> overrideOf(n, nullptr);
	for (std::size_t i = 0; i < n; ++i) {
		estimate(i);
		if (i == 0) continue; //root は足元のまま
		const auto it = m_rigOverride.find(bones[i].name);
		if (it == m_rigOverride.end()) continue;
		overrideOf[i] = &it->second;
		if (it->second.posOverridden) { ox[i] = it->second.x; oy[i] = it->second.y; }
		if (it->second.angleOverridden) angle[i] = it->second.angle;
	}

	//子の骨にパーツがあれば、長さと向きは「最初の子の根元まで」（腕・脚・髪の束が、関節でつながる）
	//【骨アニメ-1.6】子の関節を動かすと、親の向きもその子へ向き直る（向きを手で直した骨は、その向きのまま）
	for (std::size_t i = 1; i < n; ++i) {
		if (!boxes[i].has && static_cast<int>(i) != hip && static_cast<int>(i) != torso) continue;
		if (overrideOf[i] != nullptr && overrideOf[i]->angleOverridden) continue;
		for (std::size_t c = i + 1; c < n; ++c) {
			if (bones[c].parent != static_cast<int>(i) || !boxes[c].has) continue;
			if (bones[c].name.rfind("weapon_", 0) == 0) continue; //手は武器の方へ向けない（武器の根元は手の中）
			const float dx = ox[c] - ox[i], dy = oy[c] - oy[i];
			const float d = std::sqrt(dx * dx + dy * dy);
			if (d > 1.0f && static_cast<int>(i) != hip) { angle[i] = std::atan2(dy, dx) / kDegToRad; length[i] = d; }
			break;
		}
	}

	//【骨アニメ-1.6】今の関節を覚える（エディタが点を出す・ドラッグの始まりに使う）
	m_rigJoints.resize(n);
	for (std::size_t i = 0; i < n; ++i) {
		RigJoint& j = m_rigJoints[i];
		j.x = ox[i]; j.y = oy[i]; j.angle = angle[i];
		j.posOverridden = (overrideOf[i] != nullptr && overrideOf[i]->posOverridden);
		j.angleOverridden = (overrideOf[i] != nullptr && overrideOf[i]->angleOverridden);
	}

	//【PSD の確認】骨に付かなかった枠と、関節の位置があやしい骨
	//関節は「自分のパーツ」と「親（パーツのある一番近い先祖）のパーツ」の両方の近くにあるはず。どちらかから離れていたら知らせる
	m_psdReport.unboundSlots = unbound;
	m_psdReport.jointWarnings.clear();
	auto distanceOutside = [](const Box& b, float x, float y) {
		const float dx = (x < b.left) ? (b.left - x) : (x > b.right ? x - b.right : 0.0f);
		const float dy = (y < b.bottom) ? (b.bottom - y) : (y > b.top ? y - b.top : 0.0f);
		return std::sqrt(dx * dx + dy * dy);
	};
	constexpr float kJointMargin = 4.0f; //これより離れていたら知らせる（点）
	for (std::size_t i = 1; i < n; ++i) {
		if (!boxes[i].has) continue;
		const std::string note = (overrideOf[i] != nullptr && overrideOf[i]->posOverridden) ? "（手で直した位置）" : "（推し量った位置）";
		const float own = distanceOutside(boxes[i], ox[i], oy[i]);
		if (own > kJointMargin) {
			m_psdReport.jointWarnings.push_back({ bones[i].name, "関節が自分のパーツから " + std::to_string(static_cast<int>(own)) + " 点離れています" + note });
		}
		int p = bones[i].parent;
		while (p > 0 && !boxes[static_cast<std::size_t>(p)].has) p = bones[static_cast<std::size_t>(p)].parent;
		if (p > 0 && bones[i].name.rfind("weapon_", 0) != 0) {
			const float parent = distanceOutside(boxes[static_cast<std::size_t>(p)], ox[i], oy[i]);
			if (parent > kJointMargin) {
				m_psdReport.jointWarnings.push_back({ bones[i].name, "関節が親「" + bones[static_cast<std::size_t>(p)].name + "」のパーツから " + std::to_string(static_cast<int>(parent)) + " 点離れています" + note });
			}
		}
	}

	//----- ⑥ 画面での位置・向きを、親から見た値（ローカル）に直す -----
	for (std::size_t i = 0; i < n; ++i) {
		BoneSetup& b = bones[i];
		b.length = length[i];
		if (b.parent < 0) { b.x = ox[i]; b.y = oy[i]; b.rotation = angle[i]; continue; }
		const int p = b.parent;
		const float dx = ox[i] - ox[p], dy = oy[i] - oy[p];
		const float c = CosDeg(-angle[p]), s = SinDeg(-angle[p]);
		b.x = c * dx - s * dy;
		b.y = s * dx + c * dy;
		b.rotation = angle[i] - angle[p];
	}

	//----- ⑦ パーツを骨に付け替える（骨から見た位置に逆算。止まった姿の見た目は変わらない） -----
	std::vector<BoneWorld> world;
	ComputeWorld(bones, world);
	for (std::size_t ri = 0; ri < setup.regions.size() && ri < regionSlot.size(); ++ri) {
		BoneRegion& r = setup.regions[ri];
		const BoneWorld& w = world[setup.slots[regionSlot[ri]].bone];
		//止まった形の骨は回転だけ（大きさ1）なので、逆は転置：local = R^T × (p − 骨の位置)
		const float dx = r.x - w.worldX, dy = r.y - w.worldY;
		r.x = w.a * dx + w.c * dy;
		r.y = w.b * dx + w.d * dy;
		r.rotation = -std::atan2(w.c, w.a) / kDegToRad;
	}

	//作った骨を骨組みに入れる
	setup.bones = std::move(bones);
	setup.boneByName = std::move(byName);
	int placed = 0;
	for (const Box& b : boxes) if (b.has) ++placed;
	if (m_rigLog) ConsoleLogger::LogF("[Bone] {}: template rig {} bones ({} with parts, {} adjusted)", charaKey, setup.bones.size(), placed, m_rigOverride.size());
}

//--------------------------------------------------------------------------------------
//【骨アニメ-1.5】点（RGBA）からテクスチャを作る
//--------------------------------------------------------------------------------------
int BoneSkeleton::AddImageFromRgba(const std::string& label, int width, int height, const std::vector<uint8_t>& rgba)
{
	BoneImage img{};
	img.path = label;
	img.width = width;
	img.height = height;

	//不透明な範囲（余白の自動切り抜きに使う。第11週-M4 と同じく、透明度 128 以上を不透明とみなす）
	int minX = INT_MAX, minY = INT_MAX, maxX = -1, maxY = -1;
	for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
		if (rgba[(static_cast<std::size_t>(y) * width + x) * 4 + 3] >= 128) {
			minX = (std::min)(minX, x); minY = (std::min)(minY, y); maxX = (std::max)(maxX, x); maxY = (std::max)(maxY, y);
		}
	}
	img.hasOpaque = (maxX >= 0);
	if (img.hasOpaque) { img.minX = minX; img.minY = minY; img.maxX = maxX + 1; img.maxY = maxY + 1; }

	//テクスチャ（変えない＝IMMUTABLE）とシェーダーから見る口（SRV）
	if (img.hasOpaque) {
		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = static_cast<UINT>(width);
		desc.Height = static_cast<UINT>(height);
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		D3D11_SUBRESOURCE_DATA data{};
		data.pSysMem = rgba.data();
		data.SysMemPitch = static_cast<UINT>(width * 4);
		ID3D11Texture2D* texture = nullptr;
		if (FAILED(Renderer::GetDevice()->CreateTexture2D(&desc, &data, &texture))) {
			ConsoleLogger::LogF("[Bone] texture create failed: {}", label);
			return -1;
		}
		const HRESULT hr = Renderer::GetDevice()->CreateShaderResourceView(texture, nullptr, &img.srv);
		texture->Release(); //SRV が持っているので、こちらの分は手放す
		if (FAILED(hr)) {
			ConsoleLogger::LogF("[Bone] SRV create failed: {}", label);
			return -1;
		}
	}

	const int index = static_cast<int>(m_images.size());
	m_images.push_back(std::move(img));
	return index;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-2】借りる組を見つける
//組：骨の名前の "Front" を "Back" に替えた骨（hair_side_Front ↔ hair_side_Back、hang_Front_01 ↔ hang_Back_01 など）
//借りる：右向きでは手前の骨だけ、左向きでは奥の骨だけに絵がある組（＝片側だけの物が、反転で奥へ回る）
//　→ 奥の骨は、手前の骨のキーを使う（反転しても同じ動きが続く）
//--------------------------------------------------------------------------------------
void BoneSkeleton::FindBorrowPairs()
{
	m_borrow.clear();
	m_hasLastDraw = false;
	if (!m_hasMirror) return; //左向きが無ければ比べられない

	//その骨組みで、その骨に付いた枠に絵が出ているか
	auto hasImage = [](const BoneSkeletonSetup& s, const std::string& boneName) {
		const auto it = s.boneByName.find(boneName);
		if (it == s.boneByName.end()) return false;
		for (const BoneSlot& slot : s.slots) {
			if (slot.bone == it->second && slot.region >= 0) return true;
		}
		return false;
	};

	for (const BoneSetup& bone : m_asIs.bones) {
		//"Front" を含む骨だけ（arm_front など小文字の front は手前・奥の組ではない）
		const std::size_t pos = bone.name.find("Front");
		if (pos == std::string::npos) continue;
		std::string backName = bone.name;
		backName.replace(pos, 5, "Back");
		if (!m_asIs.boneByName.contains(backName)) continue;

		const bool rightFront = hasImage(m_asIs, bone.name);
		const bool rightBack = hasImage(m_asIs, backName);
		const bool leftFront = hasImage(m_mirror, bone.name);
		const bool leftBack = hasImage(m_mirror, backName);
		if (rightFront && !rightBack && leftBack && !leftFront) {
			m_borrow[backName] = bone.name;
			ConsoleLogger::LogF("[Bone] {}: borrow {} <- {}", m_charaKey, backName, bone.name);
		}
	}
}

bool BoneSkeleton::LoadSetup(const std::string& jsonPath, const std::string& charaKey, BoneSkeletonSetup& out)
{
	out = {};

	//ファイルを丸ごと読む
	std::ifstream file(jsonPath, std::ios::binary);
	if (!file) {
		ConsoleLogger::LogF("[Bone] cannot open: {}", jsonPath);
		return false;
	}
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

	//JSON として読む（壊れていたら例外を出さずに失敗）
	const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
	if (root.is_discarded() || !root.is_object()) {
		ConsoleLogger::LogF("[Bone] broken json: {}", jsonPath);
		return false;
	}

	//絵の場所（JSON の skeleton.images。JSON のあるフォルダからの相対）
	const std::string jsonDir = std::filesystem::path(jsonPath).parent_path().generic_string() + "/";
	std::string imagesDir;
	if (root.contains("skeleton") && root["skeleton"].is_object()) {
		imagesDir = ReadString(root["skeleton"], "images");
	}

	//----- 骨 -----
	std::unordered_map<std::string, int> boneIndex;
	if (!root.contains("bones") || !root["bones"].is_array()) {
		ConsoleLogger::LogF("[Bone] no bones: {}", jsonPath);
		return false;
	}
	for (const auto& jb : root["bones"]) {
		BoneSetup b{};
		b.name = ReadString(jb, "name");
		const std::string parentName = ReadString(jb, "parent");
		if (!parentName.empty()) {
			const auto it = boneIndex.find(parentName);
			if (it == boneIndex.end()) {
				//親が後ろに書いてあるのは Spine の決まりに反する（壊れている）
				ConsoleLogger::LogF("[Bone] bone {} has unknown parent {}: {}", b.name, parentName, jsonPath);
				return false;
			}
			b.parent = it->second;
		}
		b.x = ReadFloat(jb, "x", 0.0f);
		b.y = ReadFloat(jb, "y", 0.0f);
		b.rotation = ReadFloat(jb, "rotation", 0.0f);
		b.scaleX = ReadFloat(jb, "scaleX", 1.0f);
		b.scaleY = ReadFloat(jb, "scaleY", 1.0f);
		b.shearX = ReadFloat(jb, "shearX", 0.0f);
		b.shearY = ReadFloat(jb, "shearY", 0.0f);
		b.length = ReadFloat(jb, "length", 0.0f);
		std::string inheritText = ReadString(jb, "inherit");
		if (inheritText.empty()) inheritText = ReadString(jb, "transform"); //古い書き出し
		b.inherit = ParseInherit(inheritText, b.name);
		boneIndex[b.name] = static_cast<int>(out.bones.size());
		out.boneByName[b.name] = static_cast<int>(out.bones.size()); //【骨アニメ-2】キーは骨を名前で指す
		out.bones.push_back(std::move(b));
	}

	//ゲーム側の決まり：先頭の骨は root（足元）
	if (out.bones.empty() || out.bones[0].parent != -1) {
		ConsoleLogger::LogF("[Bone] first bone must be root: {}", jsonPath);
		return false;
	}

	//----- 枠（並び順＝描く順番） -----
	std::unordered_map<std::string, int> slotIndex;
	std::vector<std::string> slotSetupAttachment;
	if (root.contains("slots") && root["slots"].is_array()) {
		for (const auto& js : root["slots"]) {
			BoneSlot s{};
			s.name = ReadString(js, "name");
			const std::string boneName = ReadString(js, "bone");
			const auto it = boneIndex.find(boneName);
			if (it == boneIndex.end()) {
				ConsoleLogger::LogF("[Bone] slot {} has unknown bone {} (skipped)", s.name, boneName);
				continue;
			}
			s.bone = it->second;
			slotIndex[s.name] = static_cast<int>(out.slots.size());
			out.slotByKey[StripMirrorMark(s.name)] = static_cast<int>(out.slots.size()); //【骨アニメ-2】R_ を外した名前でも引ける
			slotSetupAttachment.push_back(ReadString(js, "attachment"));
			out.slots.push_back(std::move(s));
		}
	}

	//【骨アニメ-2】枠ごとの絵の表を、枠の数だけ用意する
	out.slotAttachments.resize(out.slots.size());

	//----- 絵（default スキンの region だけ。メッシュ等は無いものとしてログ） -----
	//Spine 4.x の skins は配列（[{ "name": "default", "attachments": { 枠: { 絵: {...} } } }]）
	if (root.contains("skins") && root["skins"].is_array()) {
		for (const auto& skin : root["skins"]) {
			if (ReadString(skin, "name") != "default") continue; //今は default だけ
			if (!skin.contains("attachments") || !skin["attachments"].is_object()) continue;

			for (auto slotIt = skin["attachments"].begin(); slotIt != skin["attachments"].end(); ++slotIt) {
				const auto sIt = slotIndex.find(slotIt.key());
				if (sIt == slotIndex.end()) continue; //知らない枠
				const int slot = sIt->second;

				for (auto attIt = slotIt.value().begin(); attIt != slotIt.value().end(); ++attIt) {
					const nlohmann::json& ja = attIt.value();

					//硬い板（region）だけを扱う。type が無ければ region
					const std::string type = ReadString(ja, "type", "region");
					if (type != "region") {
						ConsoleLogger::LogF("[Bone] {}: attachment {} in slot {} is \"{}\" (only region is supported. skipped)", charaKey, attIt.key(), slotIt.key(), type);
						continue;
					}

					BoneRegion r{};
					r.name = attIt.key();
					r.x = ReadFloat(ja, "x", 0.0f);
					r.y = ReadFloat(ja, "y", 0.0f);
					r.rotation = ReadFloat(ja, "rotation", 0.0f);
					r.scaleX = ReadFloat(ja, "scaleX", 1.0f);
					r.scaleY = ReadFloat(ja, "scaleY", 1.0f);
					r.width = ReadFloat(ja, "width", 0.0f);
					r.height = ReadFloat(ja, "height", 0.0f);

					//画像の名前は path（あれば）、無ければ絵の名前
					const std::string imageName = ReadString(ja, "path", r.name);
					r.image = LoadImage(jsonDir, imagesDir, charaKey, imageName, r.width, r.height);

					const int regionIndex = static_cast<int>(out.regions.size());
					out.regions.push_back(std::move(r));

					//【骨アニメ-2】枠の中の絵の表（R_ を外した名前で引く＝右向きで打った絵の差し替えキーが、左向きの R_ の絵にも届く）
					out.slotAttachments[slot][StripMirrorMark(attIt.key())] = regionIndex;

					//止まった形で出す絵なら、枠に結び付ける
					if (slotSetupAttachment[slot] == attIt.key()) {
						out.slots[slot].region = regionIndex;
					}
				}
			}
		}
	}

	return true;
}

int BoneSkeleton::LoadImage(const std::string& jsonDir, const std::string& imagesDir, const std::string& charaKey, const std::string& imageName, float jsonWidth, float jsonHeight)
{
	//探す場所：① JSON の images（JSON のフォルダからの相対） → ② asset/image/Characters_Folder/Bone/<キャラ名>/ → ③ _Common/
	std::vector<std::string> candidates;
	if (!imagesDir.empty()) {
		candidates.push_back((std::filesystem::path(jsonDir) / imagesDir / (imageName + ".png")).lexically_normal().generic_string());
	}
	candidates.push_back(std::string(kBoneImageFolder) + charaKey + "/" + imageName + ".png");
	candidates.push_back(std::string(kBoneImageFolder) + "_Common/" + imageName + ".png");

	std::string found;
	for (const std::string& c : candidates) {
		if (std::filesystem::exists(c)) { found = c; break; }
	}
	if (found.empty()) {
		//絵の名前はあるのに PNG が無い（全体仕様書 1章：これはログを出す）
		ConsoleLogger::LogF("[Bone] {}: image not found: {}.png", charaKey, imageName);
		return -1;
	}

	//同じファイルは1回だけ読む（右向き・左向きで共有）
	const auto it = m_imageIndex.find(found);
	if (it != m_imageIndex.end()) return it->second;

	//読む（不透明な部分の外接矩形も一緒に求める＝余白の自動切り抜きに使う）
	BoneImage img{};
	img.path = found;
	TextureDecodeInfo info{};
	int w = -1, h = -1;
	if (FAILED(TryLoadTextureFromFile(Renderer::GetDevice(), found, &img.srv, w, h, &info)) || img.srv == nullptr) {
		ConsoleLogger::LogF("[Bone] {}: image load failed: {}", charaKey, found);
		return -1;
	}
	img.width = w;
	img.height = h;
	img.hasOpaque = info.hasOpaqueBounds;
	img.minX = info.opaqueMinX; img.minY = info.opaqueMinY;
	img.maxX = info.opaqueMaxX; img.maxY = info.opaqueMaxY;

	//PNG の大きさと JSON の width/height を比べる（違えばログ。全体仕様書 2-3）
	if (static_cast<int>(std::lround(jsonWidth)) != w || static_cast<int>(std::lround(jsonHeight)) != h) {
		ConsoleLogger::LogF("[Bone] {}: size mismatch {} : png {}x{} / json {}x{}", charaKey, imageName, w, h, jsonWidth, jsonHeight);
	}

	const int index = static_cast<int>(m_images.size());
	m_images.push_back(std::move(img));
	m_imageIndex[found] = index;
	return index;
}

bool BoneSkeleton::CreateQuad()
{
	if (m_quad != nullptr) return true;

	//中心が原点・1x1 の板（cls_Object と同じ並び。左上・右上・左下・右下の帯）
	const Vertex vertices[4] = {
		{ -0.5f,  0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f },
		{  0.5f,  0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f },
		{ -0.5f, -0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f },
		{  0.5f, -0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f },
	};
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = sizeof(vertices);
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	D3D11_SUBRESOURCE_DATA data{};
	data.pSysMem = vertices;
	if (FAILED(Renderer::GetDevice()->CreateBuffer(&desc, &data, &m_quad))) {
		ConsoleLogger::LogF("[Bone] {}: vertex buffer create failed", m_charaKey);
		return false;
	}
	return true;
}

void BoneSkeleton::Release()
{
	for (BoneImage& img : m_images) {
		if (img.srv != nullptr) { img.srv->Release(); img.srv = nullptr; }
	}
	m_images.clear();
	m_imageIndex.clear();
	if (m_quad != nullptr) { m_quad->Release(); m_quad = nullptr; }
	m_asIs = {};
	m_mirror = {};
	m_hasMirror = false;
	m_pose = {};
	m_borrow.clear();
	m_hasLastDraw = false;
	m_loaded = false;

	//【骨アニメ-1.6】PSD の組み立ての元・関節の手直し
	m_fromPsd = false;
	m_psdBase = {};
	m_psdRegionSlot.clear();
	m_psdMirrorRegion.clear();
	m_psdHideOnMirror.clear();
	m_psdMirrorVariants.clear();
	m_slotOverrides.clear();
	m_slotSquash.clear();
	m_slotHidden.clear(); //【骨アニメ-追加②】
	m_slotSquashByIndex.clear();
	m_templateText.clear();
	m_rigOverride.clear();
	m_rigJoints.clear();
	m_psdReport = PsdReport{}; //【PSD の確認】

	//【骨アニメ-3c】揺れもの
	m_sway = {};
	m_hasSwayBones = false;
	m_swayPose = {};

	//【骨アニメ-5】原寸の描画先（メモリ完全リセットの方針。次に描く時にまた作る）
	if (m_pixelSrv != nullptr) { m_pixelSrv->Release(); m_pixelSrv = nullptr; }
	if (m_pixelRtv != nullptr) { m_pixelRtv->Release(); m_pixelRtv = nullptr; }
	if (m_pixelTex != nullptr) { m_pixelTex->Release(); m_pixelTex = nullptr; }
	if (m_pixelBlend != nullptr) { m_pixelBlend->Release(); m_pixelBlend = nullptr; }
	m_pixelSnapX = 0.0f;
	m_pixelSnapY = 0.0f;
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3c】揺れもの
//--------------------------------------------------------------------------------------
bool BoneSkeleton::s_swayEnabled = true;

void BoneSkeleton::ResetSway()
{
	std::fill(m_sway.angle.begin(), m_sway.angle.end(), 0.0f);
	std::fill(m_sway.velocity.begin(), m_sway.velocity.end(), 0.0f);
	std::fill(m_sway.degree.begin(), m_sway.degree.end(), 0.0f);
	m_sway.hasHistory = false;
}

void BoneSkeleton::StepSway(const Vector3& footPos, bool facingRight, float scale, const BoneMotion* motion, int elapsedFrame, float stepSeconds)
{
	if (!m_loaded || !m_hasSwayBones || scale <= 0.0f) return;
	const BoneSkeletonSetup& setup = GetSetup(facingRight);
	const std::size_t n = setup.bones.size();

	//経過時間（実時間。長く止まっていた後・初めては、跳ねないように小さく抑える）
	const auto now = std::chrono::steady_clock::now();
	float dt = m_sway.active ? std::chrono::duration<float>(now - m_sway.last).count() : 0.0f;
	//【髪の揺れの時計】秒数を渡された時は、実時間ではなくその秒数で進める（ゲームの固定ステップにそろえる）
	//（前に呼んだ時刻は上書きしておく：実時間で呼ぶ側へ戻った時に、間の時間を一度に進めないように）
	if (stepSeconds > 0.0f) dt = stepSeconds;
	m_sway.last = now;
	m_sway.active = true;
	if (dt <= 0.0f) return;
	if (dt > 1.0f / 20.0f) { dt = 1.0f / 20.0f; m_sway.hasHistory = false; } //止まっていた（読み込み・一時停止の後）：速さを覚え直す

	//骨の数・向きが替わったら覚え直す（左右の反転で根元の位置が跳ぶため）
	if (m_sway.angle.size() != n) {
		m_sway.angle.assign(n, 0.0f);
		m_sway.velocity.assign(n, 0.0f);
		m_sway.degree.assign(n, 0.0f);
		m_sway.prevX.assign(n, 0.0f); m_sway.prevY.assign(n, 0.0f);
		m_sway.prevVX.assign(n, 0.0f); m_sway.prevVY.assign(n, 0.0f);
		m_sway.hasHistory = false;
	}
	if (m_sway.facingRight != facingRight) { m_sway.facingRight = facingRight; m_sway.hasHistory = false; }

	//今の姿（今の揺れも込み）：各骨の根元の位置と向き
	ComputePose(setup, motion, elapsedFrame, m_borrow, m_swayPose, &m_sway.degree);

	//キャラの位置（骨組みの大きさに直す）。キャラが走った・跳んだ分も根元の動きになる
	const float footX = footPos.x / scale, footY = footPos.y / scale;

	constexpr float kTeleport = 200.0f;  //1歩でこれ以上動いたら瞬間移動（揺らさない）
	constexpr float kMaxAlpha = 3000.0f; //角加速度の上限（ラジアン／秒²。ぶつかった瞬間などで暴れないように）
	for (std::size_t i = 0; i < n; ++i) {
		const BoneSetup& bone = setup.bones[i];
		const BoneWorld& w = m_swayPose.world[i];
		const float px = w.worldX + footX, py = w.worldY + footY;
		if (bone.swayGain <= 0.0f || !m_sway.hasHistory) {
			m_sway.prevX[i] = px; m_sway.prevY[i] = py;
			m_sway.prevVX[i] = 0.0f; m_sway.prevVY[i] = 0.0f;
			continue;
		}

		//根元の速さと、速さの変わり方（加速度）
		float vx = (px - m_sway.prevX[i]) / dt, vy = (py - m_sway.prevY[i]) / dt;
		if (std::fabs(px - m_sway.prevX[i]) > kTeleport || std::fabs(py - m_sway.prevY[i]) > kTeleport) { vx = m_sway.prevVX[i]; vy = m_sway.prevVY[i]; }
		const float ax = (vx - m_sway.prevVX[i]) / dt, ay = (vy - m_sway.prevVY[i]) / dt;
		m_sway.prevX[i] = px; m_sway.prevY[i] = py;
		m_sway.prevVX[i] = vx; m_sway.prevVY[i] = vy;

		//骨の向きに直角な向き。根元が加速すると、先は反対へ遅れる（慣性）
		const float len = std::sqrt(w.a * w.a + w.c * w.c);
		if (len < 0.0001f) continue;
		const float dx = w.a / len, dy = w.c / len;
		const float nx = -dy, ny = dx;
		const float boneLength = (std::max)(bone.length, 8.0f);
		float alpha = -(ax * nx + ay * ny) / boneLength * bone.swayGain;
		alpha = std::clamp(alpha, -kMaxAlpha, kMaxAlpha);

		//親が反転していれば（左向き）、骨から見た回転の向きも逆
		if (bone.parent >= 0) {
			const BoneWorld& p = m_swayPose.world[bone.parent];
			if (p.a * p.d - p.b * p.c < 0.0f) alpha = -alpha;
		}

		//ばね：振れた角度を 0 へ戻す力と、揺れを収める力（速さを先に直してから角度を進める＝安定しやすい）
		float& angle = m_sway.angle[i];
		float& vel = m_sway.velocity[i];
		vel += (alpha - bone.swayStiffness * angle - bone.swayDamping * vel) * dt;
		angle += vel * dt;
		const float limit = bone.swayLimit * kDegToRad;
		if (angle > limit) { angle = limit; vel = (std::min)(vel, 0.0f); }
		if (angle < -limit) { angle = -limit; vel = (std::max)(vel, 0.0f); }
		m_sway.degree[i] = angle / kDegToRad;
	}
	m_sway.hasHistory = true;
}

//--------------------------------------------------------------------------------------
// 姿勢の計算（Spine の再生部品と同じ式。親から子へ順に）
//--------------------------------------------------------------------------------------
void BoneSkeleton::ComputeWorld(const std::vector<BoneSetup>& bones, std::vector<BoneWorld>& outWorld)
{
	outWorld.resize(bones.size());

	for (std::size_t i = 0; i < bones.size(); ++i) {
		const BoneSetup& bone = bones[i];
		BoneWorld& w = outWorld[i];

		//root：自分の回転・大きさ・ゆがみだけ（足元が原点）
		if (bone.parent < 0) {
			const float rotationY = bone.rotation + 90.0f + bone.shearY;
			w.a = CosDeg(bone.rotation + bone.shearX) * bone.scaleX;
			w.b = CosDeg(rotationY) * bone.scaleY;
			w.c = SinDeg(bone.rotation + bone.shearX) * bone.scaleX;
			w.d = SinDeg(rotationY) * bone.scaleY;
			w.worldX = bone.x;
			w.worldY = bone.y;
			continue;
		}

		//子：位置は親の行列で動かす
		const BoneWorld& p = outWorld[bone.parent];
		float pa = p.a, pb = p.b, pc = p.c, pd = p.d;
		w.worldX = pa * bone.x + pb * bone.y + p.worldX;
		w.worldY = pc * bone.x + pd * bone.y + p.worldY;

		switch (bone.inherit) {
		case BoneInherit::Normal: {
			//親の行列 × 自分の行列
			const float rotationY = bone.rotation + 90.0f + bone.shearY;
			const float la = CosDeg(bone.rotation + bone.shearX) * bone.scaleX;
			const float lb = CosDeg(rotationY) * bone.scaleY;
			const float lc = SinDeg(bone.rotation + bone.shearX) * bone.scaleX;
			const float ld = SinDeg(rotationY) * bone.scaleY;
			w.a = pa * la + pb * lc;
			w.b = pa * lb + pb * ld;
			w.c = pc * la + pd * lc;
			w.d = pc * lb + pd * ld;
			break;
		}
		case BoneInherit::OnlyTranslation: {
			//親の回転・大きさは受け継がない
			const float rotationY = bone.rotation + 90.0f + bone.shearY;
			w.a = CosDeg(bone.rotation + bone.shearX) * bone.scaleX;
			w.b = CosDeg(rotationY) * bone.scaleY;
			w.c = SinDeg(bone.rotation + bone.shearX) * bone.scaleX;
			w.d = SinDeg(rotationY) * bone.scaleY;
			break;
		}
		case BoneInherit::NoRotationOrReflection: {
			//親の回転と反転を打ち消し、大きさだけ受け継ぐ
			float s = pa * pa + pc * pc;
			float prx = 0.0f;
			if (s > 0.0001f) {
				s = std::fabs(pa * pd - pb * pc) / s;
				pb = pc * s;
				pd = pa * s;
				prx = std::atan2(pc, pa) / kDegToRad;
			}
			else {
				pa = 0.0f;
				pc = 0.0f;
				prx = 90.0f - std::atan2(pd, pb) / kDegToRad;
			}
			const float rx = bone.rotation + bone.shearX - prx;
			const float ry = bone.rotation + bone.shearY - prx + 90.0f;
			const float la = CosDeg(rx) * bone.scaleX;
			const float lb = CosDeg(ry) * bone.scaleY;
			const float lc = SinDeg(rx) * bone.scaleX;
			const float ld = SinDeg(ry) * bone.scaleY;
			w.a = pa * la - pb * lc;
			w.b = pa * lb - pb * ld;
			w.c = pc * la + pd * lc;
			w.d = pc * lb + pd * ld;
			break;
		}
		case BoneInherit::NoScale:
		case BoneInherit::NoScaleOrReflection: {
			//親の回転は受け継ぐが、大きさは 1 に正規化する（NoScale は反転だけは受け継ぐ）
			const float cosine = CosDeg(bone.rotation);
			const float sine = SinDeg(bone.rotation);
			float za = pa * cosine + pb * sine;
			float zc = pc * cosine + pd * sine;
			float s = std::sqrt(za * za + zc * zc);
			if (s > 0.00001f) s = 1.0f / s;
			za *= s;
			zc *= s;
			s = std::sqrt(za * za + zc * zc);
			if (bone.inherit == BoneInherit::NoScale && (pa * pd - pb * pc < 0.0f)) s = -s;
			const float r = 3.14159265358979f / 2.0f + std::atan2(zc, za);
			const float zb = std::cos(r) * s;
			const float zd = std::sin(r) * s;
			const float la = CosDeg(bone.shearX) * bone.scaleX;
			const float lb = CosDeg(90.0f + bone.shearY) * bone.scaleY;
			const float lc = SinDeg(bone.shearX) * bone.scaleX;
			const float ld = SinDeg(90.0f + bone.shearY) * bone.scaleY;
			w.a = za * la + zb * lc;
			w.b = za * lb + zb * ld;
			w.c = zc * la + zd * lc;
			w.d = zc * lb + zd * ld;
			break;
		}
		}
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-2】キーの値を、ある時点で求める
//--------------------------------------------------------------------------------------
namespace {
	//段だけのキー（絵・表示順）：その時点までで一番新しいキー（無ければ nullptr＝止まった形のまま）
	template <class T>
	const T* LatestKey(const std::vector<T>& keys, int frame)
	{
		const T* found = nullptr;
		for (const T& k : keys) {
			if (k.frame <= frame) found = &k;
			else break;
		}
		return found;
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-2】共通の関数：経過フレーム → 各骨の姿勢・各枠の絵・描く順番
//--------------------------------------------------------------------------------------
void BoneSkeleton::ComputePose(const BoneSkeletonSetup& setup, const BoneMotion* motion, int elapsedFrame,
	const std::unordered_map<std::string, std::string>& borrow, BonePose& outPose,
	const std::vector<float>* swayDegree)
{
	//① 骨：止まった形に、動きの差を重ねる（回転・移動は足す、大きさは掛ける）
	std::vector<BoneSetup> bones = setup.bones;

	//【骨アニメ-3c】揺れもの：振れている角度を回転に足す（キーの動きの上に重ねる）
	if (swayDegree != nullptr && swayDegree->size() == bones.size()) {
		for (std::size_t i = 0; i < bones.size(); ++i) bones[i].rotation += (*swayDegree)[i];
	}
	const int frame = (motion != nullptr) ? motion->ResolveFrame(elapsedFrame) : 0;
	if (motion != nullptr) {
		for (BoneSetup& bone : bones) {
			//その骨の動き。無ければ、借りる組なら手前の骨の動きを使う
			auto it = motion->bones.find(bone.name);
			if (it == motion->bones.end()) {
				const auto b = borrow.find(bone.name);
				if (b != borrow.end()) it = motion->bones.find(b->second);
			}
			if (it == motion->bones.end()) continue;

			const BoneTimeline& t = it->second;
			bone.rotation += SampleBoneKey1(t.rotate, frame, 0.0f);
			float x = 0.0f, y = 0.0f;
			SampleBoneKey2(t.translate, frame, 0.0f, 0.0f, x, y);
			bone.x += x;
			bone.y += y;
			SampleBoneKey2(t.scale, frame, 1.0f, 1.0f, x, y);
			bone.scaleX *= x;
			bone.scaleY *= y;
		}
	}
	ComputeWorld(bones, outPose.world);

	//② 枠の絵：止まった形の絵から始め、絵の差し替えキーがあれば替える（"" は非表示）
	const std::size_t slotCount = setup.slots.size();
	outPose.slotRegion.resize(slotCount);
	for (std::size_t i = 0; i < slotCount; ++i) outPose.slotRegion[i] = setup.slots[i].region;

	//③ 描く順番：止まった形の順から始める
	outPose.drawOrder.resize(slotCount);
	for (std::size_t i = 0; i < slotCount; ++i) outPose.drawOrder[i] = static_cast<int>(i);

	if (motion == nullptr) return;

	std::vector<std::pair<int, int>> moved; //（枠の番号, 何番目に描くか）
	for (const auto& [slotKey, t] : motion->slots) {
		const auto s = setup.slotByKey.find(slotKey);
		if (s == setup.slotByKey.end()) continue; //この骨組みに無い枠（名前違い）は飛ばす
		const int slot = s->second;

		//絵の差し替え
		if (const BoneAttachmentKey* k = LatestKey(t.attachment, frame)) {
			if (k->name.empty()) {
				outPose.slotRegion[slot] = -1;
			}
			else {
				const auto& table = setup.slotAttachments[slot];
				const auto r = table.find(StripMirrorMark(k->name));
				if (r != table.end()) outPose.slotRegion[slot] = r->second;
			}
		}

		//表示順
		if (const BoneOrderKey* k = LatestKey(t.order, frame)) {
			moved.emplace_back(slot, k->index);
		}
	}

	//表示順のキーがある枠を、いったん外してから、指定の位置へ入れ直す（位置の小さい順）
	if (!moved.empty()) {
		std::vector<int> order;
		order.reserve(slotCount);
		for (int i : outPose.drawOrder) {
			bool isMoved = false;
			for (const auto& m : moved) if (m.first == i) { isMoved = true; break; }
			if (!isMoved) order.push_back(i);
		}
		std::sort(moved.begin(), moved.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
		for (const auto& m : moved) {
			const int at = std::clamp(m.second, 0, static_cast<int>(order.size()));
			order.insert(order.begin() + at, m.first);
		}
		outPose.drawOrder = std::move(order);
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3a】各骨が画面のどこに来るか
//--------------------------------------------------------------------------------------
bool BoneSkeleton::ComputeScreenBones(bool facingRight, const BoneMotion* motion, int elapsedFrame,
	float screenWidth, float screenHeight, std::vector<ScreenBone>& outBones) const
{
	outBones.clear();
	if (!m_loaded || !m_hasLastDraw) return false;

	//描画と同じ共通の関数で姿を求める
	const BoneSkeletonSetup& setup = GetSetup(facingRight);
	BonePose pose;
	ComputePose(setup, motion, elapsedFrame, m_borrow, pose, (s_swayEnabled && m_sway.active) ? &m_sway.degree : nullptr); //【骨アニメ-3c】描いた姿と線を合わせる

	//骨の点（骨のローカルの (x, 0)）を、最後に描いた時の行列で画面のピクセルに直す
	const DirectX::XMMATRIX placeViewProj = DirectX::XMLoadFloat4x4(&m_lastPlaceViewProj);
	auto toScreen = [&](float x, float y, float& outX, float& outY) {
		const DirectX::XMVECTOR p = DirectX::XMVector3TransformCoord(DirectX::XMVectorSet(x, y, 0.0f, 1.0f), placeViewProj);
		outX = (DirectX::XMVectorGetX(p) * 0.5f + 0.5f) * screenWidth;   //-1〜1 → 0〜幅
		outY = (0.5f - DirectX::XMVectorGetY(p) * 0.5f) * screenHeight;  //上が＋ → 下が＋
	};

	outBones.resize(setup.bones.size());
	for (std::size_t i = 0; i < setup.bones.size(); ++i) {
		const BoneWorld& w = pose.world[i];
		//長さが 0 の骨（root など）は、見えるように 6 ピクセル分の短い線にする
		const float len = (setup.bones[i].length > 0.0f) ? setup.bones[i].length : 6.0f;
		toScreen(w.worldX, w.worldY, outBones[i].x0, outBones[i].y0);
		toScreen(w.worldX + w.a * len, w.worldY + w.c * len, outBones[i].x1, outBones[i].y1);
	}
	return true;
}

//--------------------------------------------------------------------------------------
// 描く
//--------------------------------------------------------------------------------------
void BoneSkeleton::Draw(const Vector3& footPos, bool facingRight, float scale, const Vector4& color,
	const BoneMotion* motion, int elapsedFrame, bool screenSpace)
{
	if (!m_loaded || m_quad == nullptr) return;

	//向きで止まった形を丸ごと切り替える（反転して描く向きなら反転の骨組み。無ければ絵のまま）。動きのキーは共通
	const BoneSkeletonSetup& setup = GetSetup(facingRight);

	//【骨アニメ-2】共通の関数で、この時点の姿を求める（【骨アニメ-3c】StepSway() を呼んでいれば揺れも足す）
	ComputePose(setup, motion, elapsedFrame, m_borrow, m_pose, (s_swayEnabled && m_sway.active) ? &m_sway.degree : nullptr);

	//【口パク・まばたき】描く時だけの上書き（動きのキーの後に当てる。キーで消している枠は出さないまま）
	for (const auto& [slotKey, attachKey] : m_slotOverrides) {
		const auto s = setup.slotByKey.find(slotKey);
		if (s == setup.slotByKey.end()) continue;
		const int slot = s->second;
		if (m_pose.slotRegion[static_cast<size_t>(slot)] < 0) continue;
		const auto& table = setup.slotAttachments[static_cast<size_t>(slot)];
		const auto r = table.find(attachKey);
		if (r != table.end()) m_pose.slotRegion[static_cast<size_t>(slot)] = r->second;
	}
	//【骨アニメ-追加②】エディタで隠した枠は出さない（上書きの後に当てる＝口パクで差し替えた絵も隠れる。-1 は描く2つの道の両方で「描かない」）
	for (const std::string& key : m_slotHidden) {
		const auto s = setup.slotByKey.find(key);
		if (s != setup.slotByKey.end()) m_pose.slotRegion[static_cast<size_t>(s->second)] = -1;
	}
	m_slotSquashByIndex.assign(setup.slots.size(), 1.0f);
	for (const auto& [slotKey, scaleY] : m_slotSquash) {
		const auto s = setup.slotByKey.find(slotKey);
		if (s != setup.slotByKey.end()) m_slotSquashByIndex[static_cast<size_t>(s->second)] = scaleY;
	}

	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();

	//板を設定
	UINT stride = sizeof(Vertex);
	UINT offset = 0;
	ctx->IASetVertexBuffers(0, 1, &m_quad, &stride, &offset);

	//キャラ全体の置き方：倍率 → （透視投影なら）足元を軸にカメラへ起こす → 足元へ移す → カメラ
	//【骨アニメ-3a 詳細シーン】screenSpace の時は、カメラも板の起こしも使わない（画面の座標のまま描く。拡大したプレビュー用）
	const bool isPerspective = !screenSpace && (Renderer::GetProjectionMode() == Projection_Perspective3D);
	DirectX::XMMATRIX matrixBillboard = DirectX::XMMatrixIdentity();
	if (isPerspective) {
		matrixBillboard = DirectX::XMMatrixRotationX(DirectX::XMConvertToRadians(RootGameData::camera.GetBillboardPitchDegree()));
	}
	const DirectX::XMMATRIX matrixPlace =
		DirectX::XMMatrixScaling(scale, scale, 1.0f)
		* matrixBillboard
		* DirectX::XMMatrixTranslation(footPos.x, footPos.y, footPos.z)
		* (screenSpace ? DirectX::XMMatrixIdentity() : RootGameData::camera.BuildRenderViewMatrix(isPerspective));
	const DirectX::XMMATRIX matrixProj = Renderer::GetProjectionMatrix();

	//【骨アニメ-3a】エディタが画面の位置を求めるために、置き方 × カメラ × 投影 を覚えておく
	DirectX::XMStoreFloat4x4(&m_lastPlaceViewProj, matrixPlace * matrixProj);
	m_hasLastDraw = true;

	//左向き（root の横の大きさが負）は板が裏返るので、描く間だけ裏面カリングを切る（描いたらすぐ戻す）
	const CullMode previousCull = Renderer::GetCullMode();
	Renderer::SetCullMode(CullMode_None);

	//【骨アニメ-5】ドットを崩さない描き方（原寸で描いて点のまま拡大）。描画先が作れなければ今まで通り直接描く
	//【課題】落ち影：影の描き込みの時は使わない（原寸の描画先に描くと、シャドウマップに描けないため。直接描く）
	if (s_pixelPerfect && !Renderer::IsShadowPass() && EnsurePixelTarget()) {
		DrawPixelPerfect(setup, IsDrawnAsIs(facingRight), matrixPlace, matrixProj, color); //【絵の基準の向き】端数の向きは「絵のままか」で決める
	}
	else {
		DrawParts(setup, matrixPlace, matrixProj, color);
	}

	Renderer::SetCullMode(previousCull);
}

//--------------------------------------------------------------------------------------
// パーツを描く順に描く（今まで Draw() の中にあった物。置き方・投影・色を渡す）
//--------------------------------------------------------------------------------------
void BoneSkeleton::DrawParts(const BoneSkeletonSetup& setup, const DirectX::XMMATRIX& matrixPlace, const DirectX::XMMATRIX& matrixProj, const Vector4& color)
{
	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();

	//枠を描く順番に描く
	//【骨アニメ-2】共通の関数が決めた順番・絵で描く（表示順・絵の差し替えのキーがここに効く）
	for (const int slotIndex : m_pose.drawOrder) {
		const BoneSlot& slot = setup.slots[slotIndex];
		const int regionIndex = m_pose.slotRegion[slotIndex];
		if (regionIndex < 0) continue; //空の枠・非表示は正常（描かない）
		const BoneRegion& region = setup.regions[regionIndex];
		if (region.image < 0) continue; //画像が無い（読み込みの時にログ済み）
		const BoneImage& img = m_images[region.image];
		if (!img.hasOpaque || img.width <= 0 || img.height <= 0) continue; //完全に透明

		//① 余白を切った範囲：板の大きさと中心のずれ（絵の中心が原点・上が＋のピクセル）
		//　JSON の width/height で絵が引き伸ばされている時は、その倍率も掛ける
		const float sx = (region.width > 0.0f) ? region.width / static_cast<float>(img.width) : 1.0f;
		const float sy = (region.height > 0.0f) ? region.height / static_cast<float>(img.height) : 1.0f;
		const float bw = static_cast<float>(img.maxX - img.minX) * sx;
		float bh = static_cast<float>(img.maxY - img.minY) * sy;
		//【口パク・まばたき】枠を縦につぶす（仮のまばたき）。見える所の真ん中を軸に縮め、最低でも1点の高さは残す
		if (static_cast<size_t>(slotIndex) < m_slotSquashByIndex.size() && m_slotSquashByIndex[static_cast<size_t>(slotIndex)] < 1.0f) {
			bh = (std::max)(bh * m_slotSquashByIndex[static_cast<size_t>(slotIndex)], 1.0f);
		}
		const float cx = ((img.minX + img.maxX) * 0.5f - img.width * 0.5f) * sx;
		const float cy = (img.height * 0.5f - (img.minY + img.maxY) * 0.5f) * sy;

		//② 骨から見た絵の置き方（大きさ → 回転 → 位置）
		const DirectX::XMMATRIX matrixRegion =
			DirectX::XMMatrixScaling(bw, bh, 1.0f)
			* DirectX::XMMatrixTranslation(cx, cy, 0.0f)
			* DirectX::XMMatrixScaling(region.scaleX, region.scaleY, 1.0f)
			* DirectX::XMMatrixRotationZ(region.rotation * kDegToRad)
			* DirectX::XMMatrixTranslation(region.x, region.y, 0.0f);

		//③ 骨の姿勢（行ベクトルの決まり：点 × 行列。x' = a*x + b*y + X、y' = c*x + d*y + Y）
		const BoneWorld& bw2 = m_pose.world[slot.bone];
		const DirectX::XMMATRIX matrixBone(
			bw2.a, bw2.c, 0.0f, 0.0f,
			bw2.b, bw2.d, 0.0f, 0.0f,
			0.0f, 0.0f, 1.0f, 0.0f,
			bw2.worldX, bw2.worldY, 0.0f, 1.0f);

		//④ 余白を切った範囲だけを絵から切り出す（UV の大きさと位置）
		const DirectX::XMMATRIX matrixTex =
			DirectX::XMMatrixScaling(static_cast<float>(img.maxX - img.minX) / img.width, static_cast<float>(img.maxY - img.minY) / img.height, 1.0f)
			* DirectX::XMMatrixTranslation(static_cast<float>(img.minX) / img.width, static_cast<float>(img.minY) / img.height, 0.0f);

		//定数バッファ（cls_Object と同じ形）
		ConstBuffer cb{};
		cb.matrixProj = DirectX::XMMatrixTranspose(matrixProj);
		cb.matrixWorld = DirectX::XMMatrixTranspose(matrixRegion * matrixBone * matrixPlace);
		cb.matrixTex = DirectX::XMMatrixTranspose(matrixTex);
		cb.color = DirectX::XMFLOAT4(color.r, color.g, color.b, color.a);
		ctx->UpdateSubresource(Renderer::GetConstantBuffer(), 0, nullptr, &cb, 0, 0);

		ID3D11ShaderResourceView* srv = img.srv;
		ctx->PSSetShaderResources(0, 1, &srv);
		ctx->Draw(4, 0);
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-5】ドットを崩さない描き方
//--------------------------------------------------------------------------------------
bool BoneSkeleton::s_pixelPerfect = true;

//--------------------------------------------------------------------------------------
//【口パク・まばたき】描く時だけの上書き
//--------------------------------------------------------------------------------------
void BoneSkeleton::SetSlotOverride(const std::string& slotKey, const std::string& attachmentKey)
{
	if (attachmentKey.empty()) m_slotOverrides.erase(slotKey);
	else m_slotOverrides[slotKey] = attachmentKey;
}

void BoneSkeleton::SetSlotSquash(const std::string& slotKey, float scaleY)
{
	if (scaleY >= 1.0f) m_slotSquash.erase(slotKey);
	else m_slotSquash[slotKey] = (std::max)(scaleY, 0.0f);
}

//【骨アニメ-追加②】描く時だけ隠す枠を、丸ごと入れ替える
void BoneSkeleton::SetSlotHidden(const std::vector<std::string>& slotKeys)
{
	m_slotHidden.clear();
	for (const std::string& key : slotKeys) m_slotHidden.insert(key);
}

bool BoneSkeleton::HasAttachment(const std::string& slotKey, const std::string& attachmentKey, bool facingRight) const
{
	if (!m_loaded) return false;
	const BoneSkeletonSetup& setup = GetSetup(facingRight);
	const auto s = setup.slotByKey.find(slotKey);
	if (s == setup.slotByKey.end()) return false;
	return setup.slotAttachments[static_cast<size_t>(s->second)].contains(attachmentKey);
}

std::vector<std::string> BoneSkeleton::FindSlotKeys(const std::string& suffix) const
{
	std::vector<std::string> keys;
	if (!m_loaded) return keys;
	for (const BoneSlot& slot : m_asIs.slots) {
		if (slot.name.size() >= suffix.size() && slot.name.compare(slot.name.size() - suffix.size(), suffix.size(), suffix) == 0) keys.push_back(slot.name);
	}
	return keys;
}

bool BoneSkeleton::EnsurePixelTarget()
{
	if (m_pixelRtv != nullptr && m_pixelSrv != nullptr && m_pixelBlend != nullptr) return true;
	ID3D11Device* device = Renderer::GetDevice();
	if (device == nullptr) return false;

	//描画先の絵（色＋不透明度・描いてから絵として読む）
	D3D11_TEXTURE2D_DESC td{};
	td.Width = kPixelTargetSize;
	td.Height = kPixelTargetSize;
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	if (FAILED(device->CreateTexture2D(&td, nullptr, &m_pixelTex)) ||
		FAILED(device->CreateRenderTargetView(m_pixelTex, nullptr, &m_pixelRtv)) ||
		FAILED(device->CreateShaderResourceView(m_pixelTex, nullptr, &m_pixelSrv))) {
		ConsoleLogger::LogF("[Bone] {}: pixel target could not be created. parts are drawn directly", m_charaKey);
		s_pixelPerfect = false; //作れない環境では、今まで通りの描き方に戻す（毎フレーム作り直さない）
		return false;
	}

	//描画先へ重ねる時のブレンド：色はふだん通り、不透明度は「上に重ねる」（透明な点が、下の点の不透明度を消さないように）
	D3D11_BLEND_DESC bd{};
	bd.RenderTarget[0].BlendEnable = TRUE;
	bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
	bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	if (FAILED(device->CreateBlendState(&bd, &m_pixelBlend))) {
		s_pixelPerfect = false;
		return false;
	}
	return true;
}

void BoneSkeleton::DrawPixelPerfect(const BoneSkeletonSetup& setup, bool facingRight, const DirectX::XMMATRIX& matrixPlace, const DirectX::XMMATRIX& matrixProj, const Vector4& color)
{
	ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();
	const float size = static_cast<float>(kPixelTargetSize);

	//----- 今の描画先・ビューポート・ブレンド・ピクセルシェーダーを覚える（描き終えたら必ず戻す） -----
	ID3D11RenderTargetView* oldRtv = nullptr;
	ID3D11DepthStencilView* oldDsv = nullptr;
	ctx->OMGetRenderTargets(1, &oldRtv, &oldDsv);
	UINT viewportCount = 1;
	D3D11_VIEWPORT oldViewport{};
	ctx->RSGetViewports(&viewportCount, &oldViewport);
	ID3D11BlendState* oldBlend = nullptr;
	FLOAT oldBlendFactor[4] = {};
	UINT oldSampleMask = 0;
	ctx->OMGetBlendState(&oldBlend, oldBlendFactor, &oldSampleMask);
	const PixelShaderMode oldPsMode = Renderer::GetPixelShaderMode();

	//----- ① 原寸の描画先に描く（拡大なし・カメラなし。色は白＝色は②で掛ける） -----
	ID3D11ShaderResourceView* nullSrv = nullptr;
	ctx->PSSetShaderResources(0, 1, &nullSrv); //描画先の絵を、前に「読む側」で付けたままにしない
	ctx->OMSetRenderTargets(1, &m_pixelRtv, nullptr);
	const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	ctx->ClearRenderTargetView(m_pixelRtv, clear);
	const D3D11_VIEWPORT viewport{ 0.0f, 0.0f, size, size, 0.0f, 1.0f };
	ctx->RSSetViewports(1, &viewport);
	ctx->OMSetBlendState(m_pixelBlend, nullptr, 0xffffffff);
	if (oldPsMode != PixelShaderMode::Default) Renderer::SetPixelShaderMode(PixelShaderMode::Default); //シースルーの穴は画面の位置で切るので、描画先では使わない

	//足元を描画先の下から kPixelFootMargin の所へ。足元の端数（PSD の origin が1点なら 0.5）をずらし、パーツの縁を点の境目にそろえる
	//（反転の側は左右が反転しているので、横の端数は逆向きにずらす）
	//【絵の基準の向き】ここの facingRight には、Draw() から IsDrawnAsIs()（＝絵のままか）が渡ってくる
	const float snapX = facingRight ? m_pixelSnapX : -m_pixelSnapX;
	const float snapY = -m_pixelSnapY;
	const DirectX::XMMATRIX innerPlace = DirectX::XMMatrixTranslation(snapX, -size * 0.5f + kPixelFootMargin + snapY, 0.0f);
	const DirectX::XMMATRIX innerProj = DirectX::XMMatrixOrthographicOffCenterLH(-size * 0.5f, size * 0.5f, -size * 0.5f, size * 0.5f, ORTHO_NEAR_Z, ORTHO_FAR_Z);
	DrawParts(setup, innerPlace, innerProj, Vector4{ 1.0f, 1.0f, 1.0f, 1.0f });

	//----- 戻す -----
	ctx->OMSetRenderTargets(1, &oldRtv, oldDsv);
	if (oldRtv != nullptr) oldRtv->Release();
	if (oldDsv != nullptr) oldDsv->Release();
	ctx->RSSetViewports(1, &oldViewport);
	ctx->OMSetBlendState(oldBlend, oldBlendFactor, oldSampleMask);
	if (oldBlend != nullptr) oldBlend->Release();
	if (oldPsMode != PixelShaderMode::Default) Renderer::SetPixelShaderMode(oldPsMode);

	//----- ② 描画先の絵を1枚の板として、ふだんの置き方（拡大・カメラ）で描く。サンプラーは点のまま（Renderer の既定）なので、粒がそろって大きくなる -----
	//板の真ん中（描画先の原点）は、足元から見て ①でずらした分の逆の所
	const DirectX::XMMATRIX matrixQuad =
		DirectX::XMMatrixScaling(size, size, 1.0f)
		* DirectX::XMMatrixTranslation(-snapX, size * 0.5f - kPixelFootMargin - snapY, 0.0f)
		* matrixPlace;
	ConstBuffer cb{};
	cb.matrixProj = DirectX::XMMatrixTranspose(matrixProj);
	cb.matrixWorld = DirectX::XMMatrixTranspose(matrixQuad);
	cb.matrixTex = DirectX::XMMatrixTranspose(DirectX::XMMatrixIdentity());
	cb.color = DirectX::XMFLOAT4(color.r, color.g, color.b, color.a);
	ctx->UpdateSubresource(Renderer::GetConstantBuffer(), 0, nullptr, &cb, 0, 0);
	ctx->PSSetShaderResources(0, 1, &m_pixelSrv);
	ctx->Draw(4, 0);
	ctx->PSSetShaderResources(0, 1, &nullSrv); //次に描画先へ描く時に、読む側に付いたままにしない
}
