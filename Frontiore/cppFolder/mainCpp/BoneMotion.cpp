#include "../../headerFolder/mainHeader/BoneMotion.h"
#include "../../headerFolder/mainHeader/AnimationData.h"  //TryParseAnimationActionKeyName() 等（コマ送りと同じ鍵の名前）
#include "../../headerFolder/System/ConsoleLogger.h"      //ログはコンソールへ

#include <algorithm> //std::stable_sort（キーをフレーム順に並べる）
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp> //JSON の読み書き（AL-7 のアニメーションファイルと同じ）

namespace {
	//動きのファイルの置き場所（骨組みの JSON と同じフォルダ）
	constexpr const char* kBoneFolder = "asset/bin/data/Animation/Bone/";

	//止まっている時の動きの鍵の名前（骨アニメだけ）
	constexpr const char* kIdleName = "Idle";

	//【St7 骨の立ち絵】会話の動きの印（"Talk_Normal" → 会話の動き "Normal"）
	constexpr const char* kTalkPrefix = "Talk_";

	std::string MotionPath(const std::string& charaKey) {
		return std::string(kBoneFolder) + charaKey + "_Motion.json";
	}

	//補間の名前 ↔ 列挙
	BoneCurve ParseCurve(const nlohmann::json& j) {
		const auto it = j.find("curve");
		if (it == j.end() || !it->is_string()) return BoneCurve::Linear;
		const std::string s = it->get<std::string>();
		if (s == "stepped") return BoneCurve::Stepped;
		if (s == "easeInOut") return BoneCurve::EaseInOut;
		return BoneCurve::Linear;
	}
	const char* CurveName(BoneCurve c) {
		switch (c) {
		case BoneCurve::Stepped:   return "stepped";
		case BoneCurve::EaseInOut: return "easeInOut";
		default:                   return "linear";
		}
	}

	//数を、無ければ既定値で読む
	float ReadF(const nlohmann::json& j, const char* key, float def) {
		const auto it = j.find(key);
		return (it != j.end() && it->is_number()) ? it->get<float>() : def;
	}
	int ReadI(const nlohmann::json& j, const char* key, int def) {
		const auto it = j.find(key);
		return (it != j.end() && it->is_number()) ? it->get<int>() : def;
	}

	//キーをフレーム順に並べる（手で書いた時に順番が崩れていても動くように）
	template <class T>
	void SortByFrame(std::vector<T>& keys) {
		std::stable_sort(keys.begin(), keys.end(), [](const T& a, const T& b) { return a.frame < b.frame; });
	}
}

//--------------------------------------------------------------------------------------
// R_ を外す
//--------------------------------------------------------------------------------------
std::string StripMirrorMark(const std::string& name)
{
	//頭に付く形："R_04-60_head_base" → "04-60_head_base"
	if (name.size() > 2 && name[0] == 'R' && name[1] == '_') {
		return name.substr(2);
	}
	//番号の直後に付く形："02-20R__ahoge" → "02-20" + "_ahoge"（番号は「数字2つ・ハイフン・数字2つ」）
	if (name.size() > 7 &&
		std::isdigit(static_cast<unsigned char>(name[0])) && std::isdigit(static_cast<unsigned char>(name[1])) && name[2] == '-' &&
		std::isdigit(static_cast<unsigned char>(name[3])) && std::isdigit(static_cast<unsigned char>(name[4])) &&
		name[5] == 'R' && name[6] == '_') {
		return name.substr(0, 5) + name.substr(7);
	}
	return name;
}

//--------------------------------------------------------------------------------------
// 補間
//--------------------------------------------------------------------------------------
float ApplyBoneCurve(BoneCurve curve, float t)
{
	if (t <= 0.0f) return 0.0f;
	if (t >= 1.0f) return 1.0f;
	switch (curve) {
	case BoneCurve::Stepped:   return 0.0f;                       //次のキーまで前の値のまま
	case BoneCurve::EaseInOut: return t * t * (3.0f - 2.0f * t); //ゆっくり始まり、ゆっくり終わる（smoothstep）
	default:                   return t;                          //直線
	}
}

//--------------------------------------------------------------------------------------
//【骨アニメ-3a】キーの値を求める（骨アニメ-2 で BoneSkeleton.cpp の中にあったものを、エディタからも使えるようにここへ移した）
//--------------------------------------------------------------------------------------
float SampleBoneKey1(const std::vector<BoneKey1>& keys, int frame, float defaultValue)
{
	if (keys.empty()) return defaultValue;
	if (frame <= keys.front().frame) return keys.front().value;
	for (std::size_t i = 0; i + 1 < keys.size(); ++i) {
		const BoneKey1& k0 = keys[i];
		const BoneKey1& k1 = keys[i + 1];
		if (frame < k1.frame) {
			const float t = ApplyBoneCurve(k0.curve, static_cast<float>(frame - k0.frame) / static_cast<float>(k1.frame - k0.frame));
			return k0.value + (k1.value - k0.value) * t;
		}
	}
	return keys.back().value;
}

void SampleBoneKey2(const std::vector<BoneKey2>& keys, int frame, float defX, float defY, float& outX, float& outY)
{
	outX = defX;
	outY = defY;
	if (keys.empty()) return;
	if (frame <= keys.front().frame) { outX = keys.front().x; outY = keys.front().y; return; }
	for (std::size_t i = 0; i + 1 < keys.size(); ++i) {
		const BoneKey2& k0 = keys[i];
		const BoneKey2& k1 = keys[i + 1];
		if (frame < k1.frame) {
			const float t = ApplyBoneCurve(k0.curve, static_cast<float>(frame - k0.frame) / static_cast<float>(k1.frame - k0.frame));
			outX = k0.x + (k1.x - k0.x) * t;
			outY = k0.y + (k1.y - k0.y) * t;
			return;
		}
	}
	outX = keys.back().x;
	outY = keys.back().y;
}

const char* GetBoneMotionKeyName(const BoneMotion& m)
{
	if (!m.talkName.empty()) return "Talk"; //【St7 骨の立ち絵】会話の動き（名前は talkName）
	if (m.isIdle) return kIdleName;
	if (m.actionKind != PlayerActionKind::None) return GetAnimationActionKeyName(m.actionKind);
	return GetAnimationVisualStateKeyName(m.visualState);
}

//--------------------------------------------------------------------------------------
// 経過フレームを動きの中のフレームに直す
//--------------------------------------------------------------------------------------
int BoneMotion::ResolveFrame(int elapsedFrame) const
{
	if (elapsedFrame < 0) elapsedFrame = 0;
	if (length <= 0) return elapsedFrame;                    //長さ無し：そのまま（最後のキーの後は最後の値）
	if (loop) return elapsedFrame % length;                  //ループ：1周の中に畳む
	return (elapsedFrame < length) ? elapsedFrame : length;  //ループしない：最後で止める
}

//--------------------------------------------------------------------------------------
// 読み込み
//--------------------------------------------------------------------------------------
bool BoneMotionSet::Load(const std::string& charaKey)
{
	motions.clear();

	//無いのは正常（動きをまだ作っていない）
	const std::string path = MotionPath(charaKey);
	if (!std::filesystem::exists(path)) return true;

	std::ifstream file(path, std::ios::binary);
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
	if (root.is_discarded() || !root.is_object() || !root.contains("motions") || !root["motions"].is_array()) {
		ConsoleLogger::LogF("[BoneMotion] broken file: {}", path);
		return false;
	}

	for (const auto& jm : root["motions"]) {
		BoneMotion m{};

		//鍵："Idle" → 攻撃の種類 → 見た目の状態 の順に名前を比べる（知らない名前は飛ばす）
		const std::string action = jm.value("action", std::string());
		const std::size_t talkPrefixLength = std::char_traits<char>::length(kTalkPrefix);
		if (action.size() > talkPrefixLength && action.compare(0, talkPrefixLength, kTalkPrefix) == 0) {
			m.talkName = action.substr(talkPrefixLength); //【St7 骨の立ち絵】会話の動き
		}
		else if (action == kIdleName) {
			m.isIdle = true;
		}
		else if (!TryParseAnimationActionKeyName(action, m.actionKind) && !TryParseAnimationVisualStateKeyName(action, m.visualState)) {
			ConsoleLogger::LogF("[BoneMotion] {}: unknown action \"{}\" (skipped)", charaKey, action);
			continue;
		}
		m.step = ReadI(jm, "step", 0);
		m.loop = jm.value("loop", false);
		m.length = ReadI(jm, "length", 0);

		//骨の動き
		if (jm.contains("bones") && jm["bones"].is_object()) {
			for (auto it = jm["bones"].begin(); it != jm["bones"].end(); ++it) {
				BoneTimeline t{};
				const auto& jb = it.value();
				if (jb.contains("rotate")) for (const auto& k : jb["rotate"]) t.rotate.push_back({ ReadI(k, "frame", 0), ReadF(k, "value", 0.0f), ParseCurve(k) });
				if (jb.contains("translate")) for (const auto& k : jb["translate"]) t.translate.push_back({ ReadI(k, "frame", 0), ReadF(k, "x", 0.0f), ReadF(k, "y", 0.0f), ParseCurve(k) });
				if (jb.contains("scale")) for (const auto& k : jb["scale"]) t.scale.push_back({ ReadI(k, "frame", 0), ReadF(k, "x", 1.0f), ReadF(k, "y", 1.0f), ParseCurve(k) });
				SortByFrame(t.rotate);
				SortByFrame(t.translate);
				SortByFrame(t.scale);
				m.bones[it.key()] = std::move(t);
			}
		}

		//枠の動き（名前は R_ を外した形で持つ）
		if (jm.contains("slots") && jm["slots"].is_object()) {
			for (auto it = jm["slots"].begin(); it != jm["slots"].end(); ++it) {
				SlotTimeline t{};
				const auto& js = it.value();
				if (js.contains("attachment")) for (const auto& k : js["attachment"]) t.attachment.push_back({ ReadI(k, "frame", 0), k.value("name", std::string()) });
				if (js.contains("order")) for (const auto& k : js["order"]) t.order.push_back({ ReadI(k, "frame", 0), ReadI(k, "index", 0) });
				SortByFrame(t.attachment);
				SortByFrame(t.order);
				m.slots[StripMirrorMark(it.key())] = std::move(t);
			}
		}

		motions.push_back(std::move(m));
	}

	ConsoleLogger::LogF("[BoneMotion] {}: loaded {} motions", charaKey, motions.size());
	return true;
}

//--------------------------------------------------------------------------------------
// 書き出し
//--------------------------------------------------------------------------------------
bool BoneMotionSet::Save(const std::string& charaKey) const
{
	nlohmann::ordered_json root;
	root["version"] = 1;
	root["motions"] = nlohmann::ordered_json::array();

	for (const BoneMotion& m : motions) {
		nlohmann::ordered_json jm;
		jm["action"] = m.talkName.empty() ? std::string(GetBoneMotionKeyName(m)) : (kTalkPrefix + m.talkName); //【St7 骨の立ち絵】会話の動きは "Talk_<名前>"
		jm["step"] = m.step;
		jm["loop"] = m.loop;
		jm["length"] = m.length;

		nlohmann::ordered_json jb = nlohmann::ordered_json::object();
		for (const auto& [name, t] : m.bones) {
			nlohmann::ordered_json jt;
			if (!t.rotate.empty()) { auto& a = jt["rotate"]; for (const auto& k : t.rotate) a.push_back({ {"frame", k.frame}, {"value", k.value}, {"curve", CurveName(k.curve)} }); }
			if (!t.translate.empty()) { auto& a = jt["translate"]; for (const auto& k : t.translate) a.push_back({ {"frame", k.frame}, {"x", k.x}, {"y", k.y}, {"curve", CurveName(k.curve)} }); }
			if (!t.scale.empty()) { auto& a = jt["scale"]; for (const auto& k : t.scale) a.push_back({ {"frame", k.frame}, {"x", k.x}, {"y", k.y}, {"curve", CurveName(k.curve)} }); }
			jb[name] = jt;
		}
		jm["bones"] = jb;

		nlohmann::ordered_json js = nlohmann::ordered_json::object();
		for (const auto& [name, t] : m.slots) {
			nlohmann::ordered_json jt;
			if (!t.attachment.empty()) { auto& a = jt["attachment"]; for (const auto& k : t.attachment) a.push_back({ {"frame", k.frame}, {"name", k.name} }); }
			if (!t.order.empty()) { auto& a = jt["order"]; for (const auto& k : t.order) a.push_back({ {"frame", k.frame}, {"index", k.index} }); }
			js[name] = jt;
		}
		jm["slots"] = js;

		root["motions"].push_back(jm);
	}

	//一時ファイルに書いてから置き換える（書いている途中で落ちても、前のファイルが壊れないように）
	const std::string path = MotionPath(charaKey);
	const std::string tmp = path + ".tmp";
	{
		std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
		if (!out) {
			ConsoleLogger::LogF("[BoneMotion] cannot write: {}", tmp);
			return false;
		}
		out << root.dump(2);
	}
	std::error_code ec;
	std::filesystem::rename(tmp, path, ec);
	if (ec) {
		ConsoleLogger::LogF("[BoneMotion] cannot replace: {} ({})", path, ec.message());
		return false;
	}
	return true;
}

//--------------------------------------------------------------------------------------
// 鍵で引く
//--------------------------------------------------------------------------------------
const BoneMotion* BoneMotionSet::FindAction(PlayerActionKind kind, int step) const
{
	for (const BoneMotion& m : motions) {
		if (!m.isIdle && m.actionKind == kind && kind != PlayerActionKind::None && m.step == step) return &m;
	}
	return nullptr;
}

const BoneMotion* BoneMotionSet::FindVisual(PlayerVisualState state) const
{
	for (const BoneMotion& m : motions) {
		if (!m.isIdle && m.actionKind == PlayerActionKind::None && m.visualState == state && state != PlayerVisualState::None) return &m;
	}
	return nullptr;
}

const BoneMotion* BoneMotionSet::FindIdle() const
{
	for (const BoneMotion& m : motions) {
		if (m.isIdle) return &m;
	}
	return nullptr;
}

const BoneMotion* BoneMotionSet::FindTalk(const std::string& name) const
{
	if (name.empty()) return nullptr;
	for (const BoneMotion& m : motions) {
		if (m.talkName == name) return &m;
	}
	return nullptr;
}
