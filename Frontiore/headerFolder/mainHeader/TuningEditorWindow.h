#pragma once
#include <string>  //std::stringを使うために必要
#include <vector>  //std::vectorを使うために必要
#include "imgui/imgui.h" //ImGuiTextFilter（検索欄）をメンバに持つために必要
#include "PlayerActionKind.h" //【AL-3 10A1】今のアクションの種類を受け取るために必要（中身が列挙型だけなので軽い）

#include <unordered_map> //【AL-7 A2】プレビュー再生のシートの画像（パス → 画像）の対応表に使うために必要

struct ComboStepData; //前方宣言（P1のタイムラインで参照を受け取るだけ）
struct AnimationClip; //【AL-7 A2】前方宣言（P1のコマの帯・アニメーションの欄でポインタを受け取るだけ）
struct ID3D11ShaderResourceView; //【AL-7 A2】前方宣言（プレビュー再生の画像をポインタで持つだけ。d3d11.h をこのヘッダーに巻き込まないため）

//【AL-1 Act17】パラメータ調整の窓（F8）に渡す情報
//窓は StageData を直接知らない。必要な情報は sceneMainGame がここに詰めて渡す（橋渡し）
//AL-3以降でアクションを足す時も、この構造体に1項目足すだけで済む（ピラー④）
struct TuningWindowContext
{
	int currentCharaIndex = 0;    //今のキャラの番号（Character::CharactersID を int にしたもの）
	bool isPaused = false;        //一時停止中か
	bool isAttacking = false;     //攻撃中か
	int currentStepIndex = -1;    //実行中の段番号（攻撃していなければ -1）
	int currentStepFrameCount = 0; //実行中の段の経過フレーム数
	PlayerActionKind executingKind = PlayerActionKind::None; //【AL-3 10A1】今のアクションの種類
	float smashCooldownRemainingSeconds = 0.0f;              //【AL-3 10A1】スマッシュのクールダウンの残り（秒）
	bool isPostHitInvincible = false;                        //【AL-5 11A2】被弾後の無敵中か
	bool isActionInvincible = false;                         //【AL-5 11A2】アクション中の無敵か（レイヤー間移動中）
	int chaseTravelFrames = 0;                               //【AL-5 11A1】実行中のチェイスの移動フレーム数
	bool hasChaseCandidate = false;                          //【AL-5 11A1】今チェイスを出せて、候補がいるか（P3の押せる条件）
};

//【AL-1 Act17】パラメータ調整の窓からの要求
//窓のボタンは「要求の印」を立てるだけ。実際にゲームへ効かせるのは sceneMainGame（と StageData）
struct TuningWindowRequests
{
	bool togglePause = false;  //一時停止を切り替えたい
	bool stepOneFrame = false; //1フレーム送りしたい
	int executeStep = -1;      //P3：この段から通常攻撃を始めたい（-1＝要求なし）
	int previewStep = -1;      //P4：この段の判定を常に表示したい（-1＝表示しない）
	int globalStopFrames = 0;  //【AL-3】開発用：全体ストップをこのフレーム数かけたい（0＝要求なし）
	int debugLaunchDirection = 0; //【AL-3 10A3】開発用：一番近い敵を飛ばしたい（+1＝奥へ、−1＝手前へ、0＝要求なし）
	int playEffectID = 0;          //【AL-3 10A1】P2：この演出をプレイヤーの位置で再生したい（0＝要求なし）
	bool executeSmash = false;     //【AL-3 10A1】P3：スマッシュを実行したい
	bool previewSmash = false;     //【AL-3 10A1】P4：スマッシュの判定を常に表示したい
	bool resetSmashCooldown = false; //【AL-3 10A1】開発用：スマッシュのクールダウンを0にしたい
	bool executeChase = false;       //【AL-5 11A1】P3：チェイスを実行したい（候補がいる時だけ）
	bool previewChase = false;       //【AL-5 11A1】P4：チェイスの判定を常に表示したい
	bool fillOugiGauge = false;      //【AL-6 13A1】開発用：必殺技のゲージを満タンにしたい
	bool reloadAnimationSheets = false; //【AL-7 A2】アニメーションファイルを読み直したので、プレイヤーのシートも読み直したい
};

//【AL-1 Act17】パラメータ調整の窓（開発ビルドのみで使う）
//登録簿（RootGameData::tuningRegistry）を見て表示・編集するだけ。新しい値は登録の1行で窓に出る
class TuningEditorWindow
{
public:
	//【AL-7 A2】既定の作り方はそのまま使う（下でデストラクタを書くと、書かないと作られなくなるものがあるため明示する）
	TuningEditorWindow() = default;

	//【AL-7 A2】プレビュー再生の画像を後始末する
	~TuningEditorWindow() { ReleasePreviewTextures(); }

	//【AL-7 A2】コピーはしない（プレビュー再生の画像のポインタを2つの窓で持つと、2回後始末してしまうため）
	//「= delete」：この関数は使えない、とコンパイラに伝える書き方（使おうとするとビルドエラーになる）
	TuningEditorWindow(const TuningEditorWindow&) = delete;
	TuningEditorWindow& operator=(const TuningEditorWindow&) = delete;

	//【AL-7 A2】プレビュー再生の画像を全部後始末する（シーンの Uninit()・アニメーションの読み直しで呼ぶ。次に見る時に読み直す）
	void ReleasePreviewTextures(void);

	//窓の開閉を切り替える（F8）
	void ToggleOpen(void) { m_isOpen = !m_isOpen; }

	//窓を描き、要求を返す（閉じていれば何もしない要求を返す）
	//★ImGuiの窓を描くので、シーンの Draw() の中（NewFrame〜Render の間）で呼ぶこと★
	TuningWindowRequests Draw(const TuningWindowContext& context);

private:
	//木の節（共通/プレイヤー/敵 → 対象ID → アクション種別 → 段）
	struct TreeNode
	{
		std::string label;             //表示する名前（例：「プレイヤー」「CAESIUS」「1段目」）
		std::string pathText;          //どこの節かの道筋（例：Player/CAESIUS/NormalAttack/0）。ImGuiのIDにも使う
		int parent = -1;               //親の節の番号（根は -1）
		std::vector<int> children;     //子の節の番号の一覧
		std::vector<size_t> entryIndices; //この節に直接ぶら下がる項目の番号の一覧
		int changedCount = 0;          //この下で既定値から変えた項目の数（毎フレーム数え直す）
		int charaIndex = -1;           //プレイヤーの節なら、そのキャラの番号（それ以外は -1）
		int stepIndex = -1;            //通常攻撃の段の節なら、その段番号（それ以外は -1）
		bool isSmash = false;          //【AL-3 10A1】スマッシュの節か（段番号なしで登録されているため、段番号では見分けられない）
		bool isChase = false;          //【AL-5 11A1】チェイスの節か（スマッシュと同じく段番号なしで登録されている）
	};

	//木を作る（登録の締め切り後に1回だけ。項目の数は変わらないため毎フレーム作り直さない）
	void BuildTree(void);

	//子の節を名前で探し、無ければ作って番号を返す
	int FindOrCreateChild(int parentIndex, const std::string& label, const std::string& pathText);

	//「プレイヤー → 指定キャラ」の節を選び、開いた状態にする（開いた時・「今のキャラへ」）
	void SelectCharaNode(int charaIndex);

	//木の各節の「変えた数」を数え直す（1フレームに1回、全項目を1周する）
	void CountChanges(void);

	//上の操作ボタン・検索欄の行
	void DrawToolbar(const TuningWindowContext& context, TuningWindowRequests& requests);

	//実行中の1行
	void DrawRunningLine(const TuningWindowContext& context);

	//【AL-3】開発用の欄（全体ストップ等。10A3・10A1でボタンを足していく）
	void DrawDevTools(TuningWindowRequests& requests);

	//確認の小窓（読み直し・全部既定へ）
	void DrawConfirmPopups(void);

	//左の木（節1つ分。子は再帰で描く）
	void DrawTreeNode(int nodeIndex);

	//右側：選んでいる節の項目（子の節の項目も見出しつきで並べる）
	void DrawSelectedNode(const TuningWindowContext& context, TuningWindowRequests& requests);

	//右側：節1つ分の項目を描く（子の節は見出しをつけて再帰で描く）
	void DrawNodeEntries(int nodeIndex, bool showHeading);

	//右側：検索欄に文字がある間の、一致した項目の一覧
	void DrawSearchResults(void);

	//項目1行（表示名・入力欄・単位・戻）
	void DrawEntryRow(size_t entryIndex);

	//P1：段のタイムライン表示
	//【AL-3 10A1】段のデータを直接受け取る形にした（通常攻撃の段とスマッシュの段の両方で使う）
	//isSmash：スマッシュの段か（受付の帯を「受付開始 ≧ 判定フレーム」に補正して描く）
	//isRunning：この段を今まさに実行中か（経過フレームの縦線を引く）
	//【AL-5 11A1】chaseTravelFrames：チェイスの段なら移動フレーム数（0＝チェイスではない）
	//チェイスの時は「移動」の帯を足し、段の長さ・判定・受付はゲームと同じ ResolveChaseStepTiming() の補正後の値で描く
	//【AL-7 A2】clip：この段のアニメーション（あれば「コマ」の行を足す。nullptr なら足さない）
	//previewFrame：プレビュー再生の位置（0以上なら別の色の縦線を引く。-1＝引かない）
	void DrawStepTimeline(const ComboStepData& step, bool isSmash, bool isRunning, int runningFrameCount, int chaseTravelFrames = 0,
		const AnimationClip* clip = nullptr, int previewFrame = -1);

	//【AL-7 A2】P1の下の「アニメーション」の欄（プレビュー再生・コマの編集・保存・読み直し）
	//kind・step：選んでいる段（アニメーションを引く鍵）。isRunning：選んでいる段を今まさに実行中か
	//chaseTravelFrames：チェイスの段なら移動フレーム数（0＝チェイスではない。プレビューで移動中を「見えない」と出すのに使う）
	void DrawAnimationPanel(const TreeNode& node, PlayerActionKind kind, int step, const ComboStepData& stepData, bool isSmash,
		bool isRunning, int chaseTravelFrames, const TuningWindowContext& context, TuningWindowRequests& requests);

	//【AL-7 A2】プレビュー再生（窓の中だけで、コマを再生する。ゲームの描画・時計には効かない）
	void DrawAnimationPreview(const AnimationClip& clip, int duration, const std::vector<int>& hitFrames, int chaseTravelFrames);

	//【AL-7 A2】コマの列の編集（今のキャラの段の時だけ）
	void DrawAnimationFrameEditor(AnimationClip& clip, int charaIndex, bool isRunning, const TuningWindowContext& context);

	//【AL-7 A2】アニメーションの保存・読み直しのボタンと、読み直しの確認の小窓（今のキャラの分）
	void DrawAnimationFileButtons(int charaIndex, TuningWindowRequests& requests);

	//【AL-7 A2】アニメーションの未保存の印（キャラごと）を読む・付ける・消す
	bool IsAnimationUnsaved(int charaIndex) const;
	void SetAnimationUnsaved(int charaIndex, bool isUnsaved);
	bool HasAnyAnimationUnsaved(void) const;

	//【AL-7 A2】プレビュー再生で使うシートの画像を返す（まだ読んでいなければ読む。読めなければ nullptr。失敗も覚えて何度も読まない）
	ID3D11ShaderResourceView* GetPreviewTexture(const std::string& path, int& outWidth, int& outHeight);

	//P3・P4：選んでいる段の操作
	void DrawStepPreviewControls(const TreeNode& node, const TuningWindowContext& context, TuningWindowRequests& requests);

	//【AL-3 10A1】P3・P4：スマッシュの節の操作（「この技を実行」・判定を常に表示）
	void DrawSmashPreviewControls(const TreeNode& node, const TuningWindowContext& context, TuningWindowRequests& requests);

	//【AL-5 11A1】P3・P4：チェイスの節の操作（「この技を実行」は候補がいる時だけ・判定を常に表示）
	void DrawChasePreviewControls(const TreeNode& node, const TuningWindowContext& context, TuningWindowRequests& requests);

	//【AL-3 10A1】P2：演出のプレビュー再生（演出の表の一覧から選んで「再生」）
	void DrawEffectPreview(TuningWindowRequests& requests);

	//窓が開いているか
	bool m_isOpen = false;

	//前のフレームで開いていたか（閉→開の瞬間を見つけるため）
	bool m_wasOpen = false;

	//未保存の変更があるか
	bool m_hasUnsavedChanges = false;

	//木の節の一覧（0番が根。根は描かない）
	std::vector<TreeNode> m_nodes;

	//項目番号 → その項目がぶら下がる節の番号（変えた数を親へ足していくのに使う）
	std::vector<int> m_entryNodeIndex;

	//木を作ったか
	bool m_isTreeBuilt = false;

	//選んでいる節の番号（-1＝何も選んでいない）
	int m_selectedNode = -1;

	//次のフレームで、選んでいる節までの道筋を開いた状態にするか
	bool m_requestOpenSelectedPath = false;

	//検索欄（ImGui標準の絞り込み）
	ImGuiTextFilter m_filter;

	//P4：判定を常に表示するか
	bool m_isHitboxPreviewEnabled = false;

	//【AL-3】開発用：全体ストップのフレーム数の入力欄の値
	int m_devGlobalStopFrames = 30;

	//【AL-3 10A1】P2：演出の表の一覧で選んでいる要素の番号（表の並びの番号。IDではない）
	int m_selectedEffectIndex = 0;

	//確認の小窓を開く要求（OpenPopup は BeginPopupModal と同じID階層で呼ぶ必要があるため、印を立てて後で開く）
	bool m_requestReloadConfirm = false;
	bool m_requestResetAllConfirm = false;

	//===== 【AL-7 A2】アニメーション =====
	//アニメーションの未保存の印（キャラの番号ごと。Act17のCSVの未保存 m_hasUnsavedChanges とは別）
	//※要素数は使う時に26人分へ広げる（このヘッダーで Character.h を読まないため）
	std::vector<bool> m_animationUnsaved;

	//アニメーションの読み直しの確認の小窓を開く要求
	bool m_requestAnimationReloadConfirm = false;

	//プレビュー再生の画像を、次のフレームの頭で後始末する要求
	//★読み直しを押したフレームでは、もう描く命令に画像が入っている（ImGuiはフレームの最後にまとめて描く）ので、その場では後始末しない★
	bool m_requestPreviewTextureRelease = false;

	//プレビュー再生の状態（選んでいる節が変わったら最初からにする）
	int m_previewNodeIndex = -1;       //プレビューしている節の番号
	int m_previewFrame = 0;            //プレビューの位置（段の経過フレーム）
	bool m_isPreviewPlaying = false;   //再生中か
	bool m_isPreviewLooping = true;    //繰り返すか
	int m_previewSpeedIndex = 0;       //速さ（0＝1倍、1＝1/2倍、2＝1/4倍）
	float m_previewTimeAccumulator = 0.0f; //1フレーム分（1/60秒）に満たない時間の貯め
	bool m_isPreviewFacingLeft = false;    //左向きで見るか（ゲームと同じく左右反転して出す）

	//プレビュー再生のシートの画像（パス → 画像）。窓が自分で読み、自分で後始末する
	struct PreviewSheet {
		ID3D11ShaderResourceView* srv = nullptr; //画像（読めなかった時は nullptr のまま＝失敗を覚えておく）
		int pixelWidth = 0;                      //画像の幅（ピクセル）
		int pixelHeight = 0;                     //画像の高さ（ピクセル）
	};
	std::unordered_map<std::string, PreviewSheet> m_previewSheets;
};
