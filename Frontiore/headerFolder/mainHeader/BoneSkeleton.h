#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set> //【骨アニメ-追加②】描く時だけ隠す枠の一覧
#include <chrono>        //【骨アニメ-3c】揺れものの経過時間
#include <d3d11.h>
#include <DirectXMath.h> //【骨アニメ-3a】最後に描いた時の行列を覚える
#include "../System/Vector.h" //Vector3・Vector4

//【骨アニメ-1】Spine の書き出し（JSON）から骨組みと止まった形を読み、骨で組み上げた姿を描く
//・動き（キー）は読まない。Spine から使うのは「骨・枠・絵・止まった形」だけ（全体仕様書 0-4）
//・絵のまま（<キャラ名>_Setup.json）と反転（<キャラ名>_SetupLeft.json）を両方読み、向きで止まった形を丸ごと切り替える
//・【絵の基準の向き】絵は全員「左向き」で描く。ゲームで左を向く時は絵のまま、右を向く時は反転して描く（kArtFacesLeft）
//・骨の本数・名前を前提にしない。JSON に書いてある通りに組み立てる（ゲーム側の決まりは「root＝足元」だけ）
//・例外を投げない：ファイルが無い・壊れている時はログを出して「骨アニメ無し」（IsLoaded()==false）として続ける
//・描く時は「足元の位置・向き・倍率」を渡すだけ。ステージ以外（会話の立ち絵など）でも、そのまま使える

//骨の受け継ぎの設定（Spine の inherit。5種）
enum class BoneInherit
{
	Normal,                 //通常（親の移動・回転・大きさ・反転をすべて受け継ぐ）
	OnlyTranslation,        //移動だけ受け継ぐ
	NoRotationOrReflection, //回転と反転を受け継がない（漫符など。左向きでも鏡文字にならない）
	NoScale,                //大きさを受け継がない
	NoScaleOrReflection,    //大きさと反転を受け継がない
};

//骨1本の止まった形（Spine の bones の1件）
struct BoneSetup
{
	std::string name;            //名前（キーは名前で骨を指す）
	int parent = -1;             //親の骨の番号（-1＝root）
	float x = 0.0f, y = 0.0f;    //親から見た位置（ピクセル・上が＋）
	float rotation = 0.0f;       //親から見た回転（度・反時計回りが＋）
	float scaleX = 1.0f, scaleY = 1.0f; //大きさ
	float shearX = 0.0f, shearY = 0.0f; //ゆがみ（度）
	float length = 0.0f;         //長さ（描画には使わない。エディタの表示用）
	BoneInherit inherit = BoneInherit::Normal; //受け継ぎの設定

	//【骨アニメ-3c】揺れもの（テンプレートの "sway"。swayGain が 0 なら揺れない）
	float swayGain = 0.0f;        //揺れの強さ（根元が速さを変えた時に、どれだけ遅れて振れるか）
	float swayStiffness = 250.0f; //ばねの強さ（大きいほど早く戻る・細かく揺れる）
	float swayDamping = 10.0f;    //揺れの収まりやすさ（大きいほど早く止まる）
	float swayLimit = 35.0f;      //振れる角度の上限（度）
};

//絵（硬い板）1枚（Spine の region attachment）
struct BoneRegion
{
	std::string name;            //絵の名前（枠の中での名前）
	int image = -1;              //画像の番号（BoneSkeleton の画像表。-1＝画像が無い）
	float x = 0.0f, y = 0.0f;    //骨から見た位置
	float rotation = 0.0f;       //骨から見た回転（度）
	float scaleX = 1.0f, scaleY = 1.0f;
	float width = 0.0f, height = 0.0f; //JSON に書いてある絵の大きさ（ピクセル）
};

//枠1つ（Spine の slots の1件。並び順＝描く順番）
struct BoneSlot
{
	std::string name;            //名前
	int bone = -1;               //付く骨の番号
	int region = -1;             //止まった形で出す絵の番号（-1＝空の枠。空の枠は正常）
};

//向き1つ分（絵のまま／反転）の骨組みと止まった形
struct BoneSkeletonSetup
{
	std::vector<BoneSetup> bones;    //親が子より前に並ぶ（Spine の決まり）
	std::vector<BoneSlot> slots;     //描く順番
	std::vector<BoneRegion> regions; //絵の一覧

	//【骨アニメ-2】名前で引く表（キーは骨・枠を名前で指すため）
	std::unordered_map<std::string, int> boneByName;  //骨の名前 → 骨の番号
	std::unordered_map<std::string, int> slotByKey;   //枠の名前（R_ を外した形）→ 枠の番号
	std::vector<std::unordered_map<std::string, int>> slotAttachments; //枠ごと：絵の名前（R_ を外した形）→ 絵の番号
};

struct BoneMotion; //【骨アニメ-2】動き（BoneMotion.h）

//骨1本の「画面での」姿勢（2x2 の行列 a b / c d と位置）。点 (x, y) は (a*x + b*y + worldX, c*x + d*y + worldY) に移る
struct BoneWorld
{
	float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f;
	float worldX = 0.0f, worldY = 0.0f;
};

//【骨アニメ-2】ある時点の姿（共通の関数 ComputePose() が求める。描画・エディタ・判定合わせの補助が使う）
struct BonePose
{
	std::vector<BoneWorld> world;   //骨ごとの画面での姿勢（骨の番号と同じ並び）
	std::vector<int> slotRegion;    //枠ごとに出す絵の番号（-1＝出さない）
	std::vector<int> drawOrder;     //描く順番（枠の番号の並び。先頭が一番奥）
};

//読み込んだ画像1枚（余白を切った範囲も持つ）
struct BoneImage
{
	std::string path;                        //読んだファイル（ログ用）
	ID3D11ShaderResourceView* srv = nullptr; //テクスチャ（このクラスが Release する）
	int width = 0, height = 0;               //画像の大きさ
	bool hasOpaque = false;                  //不透明な部分があるか（無ければ描かない）
	int minX = 0, minY = 0, maxX = 0, maxY = 0; //不透明な部分の外接矩形（左上原点・下向き。max は含まない）
};

class BoneSkeleton
{
public:
	BoneSkeleton() = default;
	~BoneSkeleton() { Release(); }

	//コピーはしない（テクスチャ・頂点バッファを持つため）
	BoneSkeleton(const BoneSkeleton&) = delete;
	BoneSkeleton& operator=(const BoneSkeleton&) = delete;

	//キャラ名（"CAESIUS" など）の骨組みを読む。asset/bin/data/Animation/Bone/<キャラ名>_Setup.json（絵のまま・必須）と
	//<キャラ名>_SetupLeft.json（反転・無ければ絵のままを使う）。読めなければ false（IsLoaded() も false）
	//※ファイル名の Left は、絵の基準が右向きだった頃の名残（中身は「反転した側」）
	bool Load(const std::string& charaKey);

	//【絵の基準の向き】PSD・Spine の絵は、全員「左向き」で描く決まり（ここ1か所で決める）
	static constexpr bool kArtFacesLeft = true;

	//【絵の基準の向き】ゲームでの向き → 絵のまま描くか（true＝絵のまま／false＝反転して描く。R_ の絵は反転の時に使う）
	static constexpr bool IsDrawnAsIs(bool facingRight) { return facingRight != kArtFacesLeft; }

	//手放す（何度呼んでもよい）
	void Release();

	//読めているか
	bool IsLoaded() const { return m_loaded; }

	//骨の親から子へ順に、画面での姿勢を求める（bones は止まった形、または動きを足した後の値）
	static void ComputeWorld(const std::vector<BoneSetup>& bones, std::vector<BoneWorld>& outWorld);

	//【骨アニメ-2】共通の関数：経過フレーム → 各骨の姿勢・各枠の絵・描く順番
	//motion が nullptr なら止まった形。borrow は「奥の骨の名前 → キーを借りる手前の骨の名前」
	//★ゲームの描画・エディタのプレビュー・判定合わせの補助がすべてこれを使う（エディタで見た通りにゲームで動く）★
	//【骨アニメ-3c】swayDegree：揺れもので足す回転（度・骨の番号と同じ並び。nullptr なら揺れなし）
	static void ComputePose(const BoneSkeletonSetup& setup, const BoneMotion* motion, int elapsedFrame,
		const std::unordered_map<std::string, std::string>& borrow, BonePose& outPose,
		const std::vector<float>* swayDegree = nullptr);

	//【骨アニメ-3c】揺れものを1歩進める（描く前に毎フレーム1回。経過時間は前に呼んだ時からの実時間）
	//footPos・scale は Draw() に渡す物と同じ（キャラが動いた分も、根元の動きとして揺れに効く）
	//★呼ばなければ揺れない（呼んだことのある骨組みだけ、Draw() で揺れを足す）★
	//【髪の揺れの時計】stepSeconds：0（省略）なら今まで通り実時間。0より大きければ、その秒数だけ進める
	//（ゲーム本編は、体が動いた固定ステップの秒数を渡す。体の時計と揺れの時計をそろえ、根元の速さのムラで髪が蹴られないように）
	void StepSway(const Vector3& footPos, bool facingRight, float scale, const BoneMotion* motion, int elapsedFrame, float stepSeconds = 0.0f);

	//【骨アニメ-3c】揺れを止めて真っ直ぐに戻す（場面転換・瞬間移動の後など）
	void ResetSway();

	//----- 【口パク・まばたき】描く時だけ、枠の絵を差し替える・つぶす（会話の立ち絵が毎フレーム決める。動きのキーより後に効く） -----
	//slotKey：枠の名前（R_ を外した形。例 "05-30_mouth"）。attachmentKey：差分の絵の名前（例 "05-30_mouth@open"）。空なら上書きをやめる
	//★その時点で枠に絵が出ている時だけ効く（動きのキーで消している枠は、出さないまま）★
	void SetSlotOverride(const std::string& slotKey, const std::string& attachmentKey);
	//枠を縦につぶす（1＝そのまま。0.1 なら細い線。差分の絵が無い子の仮のまばたき）
	void SetSlotSquash(const std::string& slotKey, float scaleY);
	//上書きを全部やめる
	void ClearSlotOverrides() { m_slotOverrides.clear(); m_slotSquash.clear(); }

	//【骨アニメ-追加②】描く時だけ、これらの枠を出さない（エディタのプレビュー用。枠の名前は R_ を外した形）
	//★描いたら必ず ClearSlotHidden() で空に戻す★（骨組みはプレイヤーの持ち物なので、残すとゲームの中で絵が消えたままになる）
	void SetSlotHidden(const std::vector<std::string>& slotKeys);
	//隠すのをやめる
	void ClearSlotHidden() { m_slotHidden.clear(); }
	//その枠に、その名前の差分の絵があるか（向きの骨組みで調べる）
	bool HasAttachment(const std::string& slotKey, const std::string& attachmentKey, bool facingRight) const;
	//名前の末尾が suffix の枠を全部集める（例 "_mouth" → "05-30_mouth"。テンプレートの番号はキャラで変わらないが、名前で探す方が丈夫）
	std::vector<std::string> FindSlotKeys(const std::string& suffix) const;

	//【骨アニメ-3c】揺れものを使うか（全体の切り替え。エディタの「道具」から切り替える）
	static bool s_swayEnabled;

	//【骨アニメ-5】ドットを崩さない描き方：キャラを原寸の描画先に一度描き、それを点のまま拡大して画面に出す
	//（回した絵でも、ドットの粒がキャラ全体で同じ大きさ・同じ格子にそろう。切ると、今まで通り1枚ずつ直接描く）
	static bool s_pixelPerfect;

	//描く：footPos＝足元（root）の位置（ピクセル・Z は描画Z）、facingRight＝右向きか、scale＝倍率、color＝色
	//【骨アニメ-2】motion・elapsedFrame：動きと経過フレーム（motion が nullptr なら止まった形）
	//透視投影で描いている時は、立ち絵と同じく足元を軸にカメラへ起こす（板の見せ方B）
	void Draw(const Vector3& footPos, bool facingRight, float scale, const Vector4& color,
		const BoneMotion* motion = nullptr, int elapsedFrame = 0,
		bool screenSpace = false); //【骨アニメ-3a 詳細シーン】true：カメラを使わず画面の座標で描く（正射影で、拡大したプレビュー用）

	//【骨アニメ-3a】骨1本の、画面の上での位置（ピクセル・左上が原点・下が＋）。根元 (x0, y0) → 先 (x1, y1)
	struct ScreenBone
	{
		float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
	};

	//【骨アニメ-3a】Draw() と同じ置き方で、各骨が画面のどこに来るかを求める（エディタの骨の線・クリックで選ぶのに使う）
	//screenWidth・screenHeight：画面（ImGui の表示）の大きさ。読めていなければ false
	//★位置・倍率・カメラは「最後に Draw() した時」のものを使う（窓を描く時は投影の設定がステージと違うため）★
	bool ComputeScreenBones(bool facingRight, const BoneMotion* motion, int elapsedFrame,
		float screenWidth, float screenHeight, std::vector<ScreenBone>& outBones) const;

	//【骨アニメ-2】向きに合った骨組み（反転して描く向きなら反転の骨組み。無ければ絵のまま）。エディタから使う
	//【絵の基準の向き】facingRight はゲームでの向き。絵のままか反転かは IsDrawnAsIs() で決める
	const BoneSkeletonSetup& GetSetup(bool facingRight) const { return (!IsDrawnAsIs(facingRight) && m_hasMirror) ? m_mirror : m_asIs; }

	//【骨アニメ-2】借りる組（奥の骨の名前 → 手前の骨の名前）
	const std::unordered_map<std::string, std::string>& GetBorrow() const { return m_borrow; }

	//----- 【骨アニメ-1.6】関節の位置の手直し（PSD から組み立てた子だけ） -----
	//テンプレートが推し量った関節（骨の根元・向き）を、人の手で上書きする。上書きは <キャラ名>_Rig.json に保存し、次に読む時にも効く
	//★座標は絵のまま（左向き）の「足元から見た位置」（ピクセル・上が＋）。反転の側は絵のままを反転して作るので、絵のままだけ持てばよい★
	//★画面から関節を直す時は、ScreenToFoot() の向きに IsDrawnAsIs(ゲームでの向き) を渡す（絵の座標で受け取るため）★

	//関節1つ（骨の根元の位置と向き）
	struct RigJoint
	{
		float x = 0.0f, y = 0.0f;    //根元（足元から見た位置・絵のまま）
		float angle = 0.0f;          //向き（度・右が0・反時計回りが＋）
		bool posOverridden = false;  //位置を手で直しているか
		bool angleOverridden = false;//向きを手で直しているか
	};

	//----- 【PSD の確認】PSD を読んだ時に気付いたこと（新しい子の PSD を入れた時に、直す所を一覧で見るため） -----
	struct PsdReport
	{
		bool fromPsd = false;                       //PSD から組み立てたか
		int canvasWidth = 0, canvasHeight = 0;      //キャンバスの大きさ
		bool footFound = false;                     //origin のレイヤーがあったか（無ければキャンバスの下の真ん中を足元にした）
		float footX = 0.0f, footY = 0.0f;           //足元（キャンバスの座標）
		int partCount = 0;                          //パーツ（枠）の数
		int mirrorCount = 0;                        //R_ の差し替えの数
		std::vector<std::string> unboundSlots;      //骨に付けられず root に付いた枠（_Template.json の slotBones か、名前を直す）
		std::vector<std::string> oddNames;          //決まりの形（NN-NN_名前）でないレイヤーの名前
		std::vector<std::string> emptyLayers;       //空のレイヤー（R_ 以外。使われない）
		std::vector<std::string> variants;          //差分の絵（@ の付いたレイヤー）
		std::vector<std::string> faceHints;         //口パク・まばたきの差分が無い所（無くても動く。仮のまばたきになる）
		struct JointWarning { std::string bone; std::string message; };
		std::vector<JointWarning> jointWarnings;    //関節の位置があやしい骨（親のパーツから離れている など）
	};
	const PsdReport& GetPsdReport() const { return m_psdReport; }

	//関節を手直しできるか（PSD から組み立てた子だけ。Spine の書き出しは Spine 側で直す）
	bool IsRigEditable() const { return m_loaded && m_fromPsd; }

	//今の関節の一覧（骨の番号と同じ並び。推し量った値＋手直しを当てた後）
	const std::vector<RigJoint>& GetRigJoints() const { return m_rigJoints; }

	//手直し：位置・向きを上書きする／上書きをやめて推し量った値へ戻す（すぐ骨組みを組み直す）
	void SetRigJointPosition(const std::string& boneName, float x, float y);
	void SetRigJointAngle(const std::string& boneName, float angle);
	void ClearRigJoint(const std::string& boneName);
	void ClearAllRigJoints();

	//手直しを <キャラ名>_Rig.json に書く（手直しが1つも無ければファイルを消す）／読み直す（ファイルの状態へ戻す）
	bool SaveRig() const;
	void ReloadRig();

	//画面のピクセル（左上が原点・下が＋）→ 足元から見た位置（facingRight の向きが＋・上が＋）。最後に Draw() した時の置き方を使う
	//・判定の4点（ゲームの座標＝向いている方が＋）：ゲームでの向きをそのまま渡す
	//・関節（絵の座標）：IsDrawnAsIs(ゲームでの向き) を渡す
	bool ScreenToFoot(float screenX, float screenY, float screenWidth, float screenHeight, bool facingRight, float& outX, float& outY) const;

	//【骨アニメ-4】足元から見た位置（facingRight の向きが＋・上が＋）→ 画面のピクセル（左上が原点・下が＋）。ScreenToFoot() の逆（判定の4点を画面に重ねるのに使う）
	bool FootToScreen(float footX, float footY, float screenWidth, float screenHeight, bool facingRight, float& outX, float& outY) const;

private:
	//【骨アニメ-1.6】PSD の組み立ての元（骨に付け替える前）から、手直しを当てて骨組みを作り直す
	void RebuildFromPsdBase(bool log);

	//【骨アニメ-1.6】<キャラ名>_Rig.json を読んで m_rigOverride に入れる
	void LoadRigOverrides();

	//【PSD の確認】気付いたこと
	PsdReport m_psdReport;

	//【骨アニメ-1.6】PSD の組み立ての元（ApplyTemplateRig の前の状態）
	bool m_fromPsd = false;
	BoneSkeletonSetup m_psdBase;                     //全部のパーツが root に付いた絵のまま
	std::vector<int> m_psdRegionSlot;                //絵の番号 → 枠の番号
	std::unordered_map<int, int> m_psdMirrorRegion;  //枠の番号 → R_ の絵の番号
	std::vector<std::string> m_psdHideOnMirror;      //反転の側で消す枠（空の R_）
	struct PsdMirrorVariant { int slot; std::string attachKey; int region; };
	std::vector<PsdMirrorVariant> m_psdMirrorVariants; //【口パク・まばたき】R_ の差分（反転の側で差し替える）

	//【口パク・まばたき】描く時の上書き（枠の名前 → 出す絵の名前／縦のつぶし具合）
	std::unordered_map<std::string, std::string> m_slotOverrides;
	std::unordered_map<std::string, float> m_slotSquash;
	std::unordered_set<std::string> m_slotHidden; //【骨アニメ-追加②】描く時だけ隠す枠（R_ を外した名前）
	std::vector<float> m_slotSquashByIndex; //描く時の作業用（枠の番号ごとのつぶし具合。1＝そのまま）
	std::string m_templateText;                      //_Template.json の中身（組み直しのたびに読まない）
	std::unordered_map<std::string, RigJoint> m_rigOverride; //手直し（骨の名前 → 値。posOverridden・angleOverridden が立っている所だけ使う）
	std::vector<RigJoint> m_rigJoints;               //今の関節（ApplyTemplateRig が書く）
	bool m_rigLog = true;                            //組み立てのログを出すか（ドラッグ中の組み直しでは出さない）

	//【骨アニメ-3c】揺れものの状態（この骨組みを描くキャラ1人分。骨の番号と同じ並び）
	struct SwayState
	{
		bool active = false;          //StepSway() を呼んだことがあるか（Draw() で揺れを足すか）
		bool hasHistory = false;      //前の位置・速さを覚えているか
		bool facingRight = true;      //前に進めた時の向き（替わったら覚え直す）
		std::vector<float> angle;     //振れている角度（ラジアン）
		std::vector<float> velocity;  //振れる速さ（ラジアン／秒）
		std::vector<float> degree;    //ComputePose() に渡す角度（度）
		std::vector<float> prevX, prevY;   //前の根元の位置
		std::vector<float> prevVX, prevVY; //前の根元の速さ
		std::chrono::steady_clock::time_point last; //前に進めた時刻
	};
	SwayState m_sway;

	//【骨アニメ-5】原寸の描画先（キャラ1人分。大きい武器を振っても切れない大きさ）
	static constexpr int kPixelTargetSize = 512;     //描画先の一辺（ピクセル。全体仕様書 3-7 の目安：横400〜500）
	static constexpr float kPixelFootMargin = 112.0f; //足元を描画先の下から何ピクセルの所に置くか（下へ振る武器の分）
	ID3D11Texture2D* m_pixelTex = nullptr;
	ID3D11RenderTargetView* m_pixelRtv = nullptr;
	ID3D11ShaderResourceView* m_pixelSrv = nullptr;
	ID3D11BlendState* m_pixelBlend = nullptr;        //描画先へ重ねる時のブレンド（透明の上に重ねても穴が開かないように、不透明度も重ねる）
	float m_pixelSnapX = 0.0f, m_pixelSnapY = 0.0f;  //足元の端数（PSD の origin が1点だと 0.5。パーツの縁を描画先の点の境目にそろえる）

	//【骨アニメ-5】描画先を作る（1回だけ。作れなければ false＝今まで通りの描き方）
	bool EnsurePixelTarget();

	//パーツを描く順に描く（置き方・投影・色を渡す。今まで Draw() の中にあった物）
	void DrawParts(const BoneSkeletonSetup& setup, const DirectX::XMMATRIX& matrixPlace, const DirectX::XMMATRIX& matrixProj, const Vector4& color);

	//【骨アニメ-5】原寸の描画先に描いてから、点のまま拡大して出す
	void DrawPixelPerfect(const BoneSkeletonSetup& setup, bool facingRight, const DirectX::XMMATRIX& matrixPlace, const DirectX::XMMATRIX& matrixProj, const Vector4& color);
	bool m_hasSwayBones = false;  //揺れる骨があるか（無ければ StepSway() は何もしない）
	BonePose m_swayPose;          //揺れの計算の作業用

private:
	//JSON 1つ分を読む（imageDir：絵を探すフォルダ）
	bool LoadSetup(const std::string& jsonPath, const std::string& charaKey, BoneSkeletonSetup& out);

	//【骨アニメ-1.5】PSD（EDGE3 の保存）から骨組みを組み立てる：全部のパーツを root に付け、キャンバスの位置のまま並べる
	//足元＝origin のレイヤーの点。R_ のレイヤーは同じ枠の別の絵（反転の時に差し替え）。反転＝root の横の大きさを −1
	bool LoadFromPsd(const std::string& psdPath, const std::string& charaKey);

	//【骨アニメ-1.5】テンプレート（_Template.json）から骨を作り、パーツの位置から関節を推し量って、パーツを骨に付け替える
	//setup は「全部のパーツが root に付いた」絵のままの骨組み。regionSlot は絵の番号 → 枠の番号
	//付け替えても止まった姿の見た目は変わらない（骨から見た位置を逆算する）。テンプレートが無ければ何もしない
	void ApplyTemplateRig(BoneSkeletonSetup& setup, const std::vector<int>& regionSlot, const std::string& charaKey);

	//【骨アニメ-1.5】点（RGBA）からテクスチャを作り、不透明な範囲も求めて画像の表に足す。戻り値は画像の番号（-1＝作れない）
	int AddImageFromRgba(const std::string& label, int width, int height, const std::vector<uint8_t>& rgba);

	//画像を読む（同じファイルは1回だけ）。戻り値は画像の番号（-1＝読めない）
	int LoadImage(const std::string& jsonDir, const std::string& imagesDir, const std::string& charaKey, const std::string& imageName, float jsonWidth, float jsonHeight);

	//板の頂点バッファを作る（1回だけ）
	bool CreateQuad();

	//【絵の基準の向き】名前は「右・左」ではなく「絵のまま・反転」で持つ（どちらがゲームの右かは IsDrawnAsIs() が決める）
	BoneSkeletonSetup m_asIs;    //絵のまま（基準＝左向き）
	BoneSkeletonSetup m_mirror;  //反転（root の横の大きさ −1。R_ の絵に差し替え済み）
	bool m_hasMirror = false;    //反転の骨組みがあるか

	std::vector<BoneImage> m_images;                    //画像の表
	std::unordered_map<std::string, int> m_imageIndex;  //ファイル → 画像の番号

	BonePose m_pose; //描く時の作業用（毎回確保しないように持っておく）

	//【骨アニメ-3a】最後に Draw() した時の「置き方 × カメラ × 投影」（エディタが画面の位置を求めるため）
	DirectX::XMFLOAT4X4 m_lastPlaceViewProj{};
	bool m_hasLastDraw = false;

	//【骨アニメ-2】借りる組（奥の骨の名前 → キーを借りる手前の骨の名前）。絵のまま・反転の骨組みを比べて自動で見つける
	std::unordered_map<std::string, std::string> m_borrow;

	//【骨アニメ-2】借りる組を見つける（Load の最後に呼ぶ）
	void FindBorrowPairs();

	ID3D11Buffer* m_quad = nullptr; //中心が原点・1x1 の板
	bool m_loaded = false;
	std::string m_charaKey;         //ログ用
};
