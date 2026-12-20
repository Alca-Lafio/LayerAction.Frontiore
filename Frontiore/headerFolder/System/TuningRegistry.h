#pragma once
#include <cstdint>        //uint8_tを使うために必要
#include <string>         //std::stringを使うために必要
#include <vector>         //std::vector（項目の配列）を使うために必要
#include <unordered_map>  //std::unordered_map（連結キー→項目番号の表）を使うために必要
#include <optional>       //std::optional（「見つからない」を表す戻り値）を使うために必要

//【AL-1 Act17】パラメータ調整の登録簿
//「どの値を・どこにあって・既定値はいくつで・どう表示するか」を一覧で持つ
//F8の窓・CSVの保存/読込・リセットは、この登録簿だけを見て動く
//（新しい値を足す時は、登録の1行を足すだけで窓にもCSVにも出る＝ピラー④）
//※Windows.hを巻き込まないよう、標準ライブラリしかインクルードしない
//※リリースビルドにも入れる（起動時にCSVを読むのに使うため）

//対象の種別（CSVでは名前で書く）
enum class TuningTargetKind : uint8_t
{
	Common, //全体共通（ActionTuning）
	Player, //プレイヤー（キャラごと）
	Enemy,  //敵（種類ごと）
};

//値の種類
enum class TuningValueType : uint8_t
{
	Float,
	Int,
	Bool,
};

//対象種別をCSV・連結キーに書く名前（英字）に変える
const char* ToKeyName(TuningTargetKind kind);

//1項目を指すキーの5つの部品
struct TuningKey
{
	TuningTargetKind kind = TuningTargetKind::Common; //対象種別
	std::string targetID;                            //対象ID（キャラ名・敵の種類名）。共通は空
	std::string actionKind;                          //アクション種別（"Body"・"NormalAttack" 等）
	int stepIndex = -1;                              //段番号（通常攻撃のみ0始まり。それ以外は -1）
	std::string paramName;                           //パラメータ名（英字。CSVに書く名前）
};

//登録簿の1項目
//★外から直接作らせない★（種類とポインタの食い違いを防ぐため、作るのは TuningRegistry の登録関数だけ）
struct TuningEntry
{
	//キーの5つの部品
	TuningTargetKind kind = TuningTargetKind::Common;
	std::string targetID;
	std::string actionKind;
	int stepIndex = -1;
	std::string paramName;

	//値の種類（下の3つのポインタ・既定値のうち、どれを使うかを決める）
	TuningValueType type = TuningValueType::Float;

	//値の場所（種類に応じて1つだけ使う。残りはnullptrのまま）
	float* pFloat = nullptr;
	int* pInt = nullptr;
	bool* pBool = nullptr;

	//既定値（登録した瞬間の値をコピーして持つ。種類に応じて1つだけ使う）
	float defaultFloat = 0.0f;
	int defaultInt = 0;
	bool defaultBool = false;

	//スライダーの最小・最大（目安。範囲外も入力できる。boolは使わない）
	float sliderMin = 0.0f;
	float sliderMax = 0.0f;

	//表示名（日本語。窓だけで使う）・単位（日本語の短い文字列。無ければ空）
	std::string displayName;
	std::string unit;

	//連結キー（5つの部品を "|" でつないだ文字列。例：Player|CAESIUS|NormalAttack|0|damage）。検索に使う
	std::string keyString;

	//===== 【AL-2 敵基盤1】上書きの組（boolと値） =====
	//この項目が「上書きの印」（RegisterOverrideFlag で登録したbool）か
	bool isOverrideFlag = false;

	//この値の項目が従う「上書きの印」の項目番号。従う印が無ければ「値が無い」（std::nullopt）
	//窓では、これを持つ行を字下げし、印が外れている間は薄く表示する
	std::optional<size_t> overrideFlagIndex;

	//上書きの印の項目だけが使う：上書きしない時に使う共通値の説明（ツールチップ用。例："ActionTuningの knockbackSpeedX・knockbackSpeedY"）
	std::string overrideCommonNote;
};

//CSVを読んだ結果
struct TuningLoadResult
{
	bool isFileFound = false; //ファイルがあったか
	int appliedLines = 0;     //値を反映した行数
	int skippedLines = 0;     //不正で飛ばした行数（空行・コメント・見出しは数えない）
};

//登録簿本体
class TuningRegistry
{
public:
	//===== 登録（種類ごとに3つ。項目は外から直接作らせない） =====
	//締め切り後・ポインタがnullptr・同じキーの2回目は、ログを出して無視する
	//【AL-2 敵基盤1】float・intは、最後の引数に「従う上書きの印のパラメータ名」を任意で渡せる（既定は空＝従わない）
	//同じ対象・アクション・段の中で探し、見つからなければログを出して普通の値として登録する
	//★印を先に登録し、従う値をその直後に登録すること★（窓は登録の順番のまま並べるので、印の直後に字下げで並ぶ）
	void RegisterFloat(const TuningKey& key, float* pValue, float sliderMin, float sliderMax,
		const std::string& displayName, const std::string& unit, const std::string& overrideFlagParamName = "");
	void RegisterInt(const TuningKey& key, int* pValue, int sliderMin, int sliderMax,
		const std::string& displayName, const std::string& unit, const std::string& overrideFlagParamName = "");
	void RegisterBool(const TuningKey& key, bool* pValue, const std::string& displayName);

	//【AL-2 敵基盤1】「上書きの印」としてboolを登録する（中身は RegisterBool と同じ＋「これは上書きの印」と記録する）
	//commonValueNote：上書きしない時に使う共通値の説明（窓のツールチップに出す）
	//CSVでは普通のboolと同じ1行として差分保存する（形式は変えない）
	void RegisterOverrideFlag(const TuningKey& key, bool* pValue, const std::string& displayName,
		const std::string& commonValueNote);

	//登録を締め切る。以後の登録はログを出して無視する
	void CloseRegistration(void);

	//締め切ったかどうか
	bool IsClosed(void) const { return m_isClosed; }

	//===== 検索・取得 =====
	//連結キーから項目番号を引く。無ければ「値が無い」（std::nullopt）を返す
	std::optional<size_t> FindIndex(const std::string& keyString) const;

	//項目の数
	size_t GetEntryCount(void) const { return m_entries.size(); }

	//項目を取得する（番号は GetEntryCount() 未満であること）
	//※返すのは const 参照だが、中のポインタの「指す先」は書き換えられる（窓が値を変えるのに使う）
	const TuningEntry& GetEntry(size_t index) const { return m_entries[index]; }

	//===== 項目に対する操作 =====
	//既定値から変わっているか（floatは既定値との完全一致で比べる。いじっていない値はビット単位で同じため）
	bool IsChanged(size_t index) const;

	//既定値へ戻す
	void ResetToDefault(size_t index);

	//全部既定値へ戻す
	void ResetAll(void);

	//スライダーの範囲（目安）の外か（boolは常にfalse）
	bool IsOutOfRange(size_t index) const;

	//今の値を文字列にする（CSVに書く形。floatは読み直すと同じ値に戻る最短の書き方）
	std::string FormatValue(size_t index) const;

	//既定値を文字列にする（ツールチップ用）
	std::string FormatDefaultValue(size_t index) const;

	//===== CSV =====
	//既定値から変わっている項目だけを書く（差分保存）。一時ファイルに書いてから置き換える
	bool SaveCsv(const std::string& path) const;

	//全項目を既定値へ戻してから、CSVの行だけを上書きする
	TuningLoadResult LoadCsv(const std::string& path);

	//5つの部品から連結キーを作る（段番号が -1 なら空にする）
	static std::string MakeKeyString(const std::string& kindName, const std::string& targetID,
		const std::string& actionKind, int stepIndex, const std::string& paramName);

private:
	//3つの登録関数の共通部分（締め切り・nullptr・重複の確認 → 連結キーを入れて配列に足す）
	//isPointerNull：種類に応じたポインタがnullptrかどうか（呼び出し側で判定して渡す）
	void RegisterCommon(const TuningKey& key, TuningEntry&& entry, bool isPointerNull);

	//【AL-2 敵基盤1】key と同じ対象・アクション・段の中から、上書きの印（パラメータ名＝flagParamName）の項目番号を探す
	//flagParamName が空なら「値が無い」。見つからない・上書きの印ではない時は、ログを出して「値が無い」を返す
	std::optional<size_t> FindOverrideFlagIndex(const TuningKey& key, const std::string& flagParamName) const;

	//項目の配列（番号で指すので、登録中に配列が増えて住所が変わっても問題ない）
	std::vector<TuningEntry> m_entries;

	//連結キーから項目番号を引く表
	std::unordered_map<std::string, size_t> m_keyToIndex;

	//登録を締め切ったか
	bool m_isClosed = false;
};
