#pragma once
#include <string>
#include <vector>
#include <unordered_map> //【骨アニメ-3b】姿勢のコピー
#include <unordered_set> //【骨アニメ-追加②】隠した骨・枠
#include <array>         //【骨アニメ-4】判定の4点
#include "PlayableCharacter.h" //PlayableCharacter::BoneEditTarget・s_bonePreview（プレビューの差し替え）
#include "BoneMotion.h"        //動き（キー）
#include "StepTimeline.h"      //【骨アニメ-4】Act17 の段のタイミング（判定・受付の帯）
#include "imgui/imgui.h"       //【骨アニメ-4】ImDrawList（帯を描く関数の引数）

//【骨アニメ-3a】骨アニメのエディタ（ImGui の窓。Debug の F3 で開閉）
//・本物のステージの床の上の継を、エディタが選んだ動き・フレームで骨描きする（描くのは共通の関数 ComputePose()）
//・骨を選ぶ（一覧から／一時停止中は画面の骨をクリック）→ 回転・移動・大きさのつまみを動かすと、今のフレームにキーが打たれる
//・時間軸：キーのある骨を1行ずつ並べ、◆ をドラッグで前後に動かす。空いた所をクリックでそのフレームへ
//・再生／停止・1コマ送り・ループ・長さ、補間の切り替え、元に戻す／やり直し（Ctrl+Z／Ctrl+Y）、保存・読み直し
//窓は StageData を知らない。シーン（sceneMainGame）が BoneEditTarget を詰めて渡す（Act17 の窓と同じ流儀）
class BoneAnimEditorWindow
{
public:
	//開閉（閉じるとプレビューも止める）
	void ToggleOpen();
	bool IsOpen() const { return m_open; }

	//シーンを出る時：閉じてプレビューを止める
	void Close();

	//【詳細シーン】専用シーン（sceneBoneAnim）の中で使うか（true なら「詳細」ボタンを出さない）
	void SetDedicatedScene(bool dedicated) { m_inDedicatedScene = dedicated; }

	//【詳細シーン】専用シーンでの窓の幅（画面の横に対する割合）。左がこの窓、右がプレビュー
	static constexpr float kDedicatedWidthRatio = 0.42f;

	//【詳細シーン】「アニメーション設定：詳細」が押されたか（押されていれば true を返して下ろす。押した時に保存は済んでいる）
	bool ConsumeDetailRequest() { const bool r = m_requestDetail; m_requestDetail = false; return r; }

	//【表情の導線】次に窓を描く時、この会話の動き（Talk_<名前>）を選ぶ。無ければ足す（ストーリーエディタの表情から飛んできた時）
	void RequestTalkMotion(const std::string& talkName) { m_requestedTalk = talkName; }

	//【表情の導線】保存していない変更があるか／保存したことにする（シーンが代わりに保存した時）
	bool IsDirty() const { return m_dirty; }
	void MarkSaved() { m_dirty = false; }

	//UI の段階で毎フレーム呼ぶ。isPaused：ゲームが一時停止中か（画面の骨をクリックで選べるのは一時停止中だけ。左クリックは攻撃になるため）
	void Draw(const PlayableCharacter::BoneEditTarget& target, bool isPaused);

private:
	//今の動き（無ければ nullptr）
	BoneMotion* CurrentMotion(BoneMotionSet& set);

	//動きの長さ（length が 0 なら最後のキー＋10、最低 30）
	static int MotionLength(const BoneMotion& m);

	//----- 【骨アニメ-追加①】骨の選択（★主と並びは、必ずこの小関数の中だけで一緒に変える★）-----
	bool IsBoneSelected(const std::string& name) const;                          //選んでいる骨か
	void SelectOnlyBone(const std::string& name);                                //その骨1本だけにする
	void ToggleBone(const std::string& name);                                    //Ctrl+クリック：足す／外す
	void MakePrimary(const std::string& name);                                   //選ばれている骨を主にする（選択の中身は変えない）
	void SelectBoneRange(const BoneSkeletonSetup& setup, const std::string& name); //Shift+クリック：主からその骨までの範囲を足す
	void SelectAllBones(const BoneSkeletonSetup& setup);                         //全部選ぶ（Ctrl+A）
	void AddChildBones(const BoneSkeletonSetup& setup);                          //子の骨も選ぶ
	void ClearBoneSelection();                                                   //選択を外す
	void ClickBone(const BoneSkeletonSetup& setup, const std::string& name, bool allowRange); //3か所のクリックの入口（Ctrl／Shift で振り分け）

	//----- 【骨アニメ-追加②】骨と絵の一覧（木）・表示の切り替え -----
	void ResetViewState();                                   //表示の状態を全部ふだんに戻す（閉じた時・キャラが替わった時）
	bool IsBoneHidden(const std::string& name) const;        //隠した骨か
	void DrawBoneTreeNode(const BoneSkeletonSetup& setup, const BoneMotion* motion, int index, int depth); //木の骨1つの行（子へ再帰）
	void ToggleBoneVisible(const BoneSkeletonSetup& setup, int index, bool withChildren); //骨の目（Shift なら下の骨と絵もそろえる）
	void ToggleSlotVisible(const std::string& key);          //絵の目

	//元に戻す：変える直前に、動きの一覧を丸ごと写して覚える
	void PushUndo(const BoneMotionSet& set);
	void Undo(BoneMotionSet& set);
	void Redo(BoneMotionSet& set);

	//窓の中の部品
	void DrawMotionSelector(BoneMotionSet& set);
	void DrawPlayback(BoneMotion* motion);
	void DrawBoneList(const BoneSkeletonSetup& setup, const BoneMotion* motion);
	void DrawBoneValues(BoneMotionSet& set, BoneMotion& motion);
	void DrawTimeline(BoneMotionSet& set, BoneMotion& motion, const BoneSkeletonSetup& setup);
	void DrawFileButtons(BoneMotionSet& set);

	//【骨アニメ-3b】枠（絵の差し替え・表示順）の欄
	void DrawSlotPanel(BoneMotionSet& set, BoneMotion& motion, const BoneSkeletonSetup& setup);

	//【骨アニメ-3b】道具の欄（オニオンスキン・姿勢のコピー／貼り付け・他のキャラの動きの取り込み）
	void DrawToolsPanel(BoneMotionSet& set, BoneMotion& motion, const BoneSkeletonSetup& setup);

	//【骨アニメ-3b】取り込める他のキャラ（<キャラ名>_Motion.json がある子）を探し直す
	void RefreshImportList();

	//画面に骨の線を重ね、一時停止中ならクリックで骨を選ぶ
	void DrawBoneOverlay(const PlayableCharacter::BoneEditTarget& target, const BoneMotion* motion, bool isPaused);

	//----- 【骨アニメ-4】Act17 との結び付け -----
	//今の動きに対応する Act17 の段（通常攻撃・スマッシュ・チェイス）。無ければ nullptr。outInfo に判定フレーム・受付を入れる
	ComboStepData* CurrentStepData(const BoneMotion& motion, StepTimelineInfo& outInfo) const;

	//時間軸の上の「判定・受付」の帯（読むだけ。Act17 で値を変えるとその場で動く）
	void DrawStepBand(const BoneMotion& motion, ImDrawList* dl, float left, float gridX, float right, float y, float height, float pxPerFrame, int length) const;

	//画面に判定の4点を重ねる（判定が出ているフレームは濃く）
	void DrawHitboxOverlay(const PlayableCharacter::BoneEditTarget& target, const BoneMotion& motion) const;

	//道具の欄の「判定を骨に合わせる」
	void DrawHitboxAssist(BoneMotion& motion);

	//【骨アニメ-4】判定を画面で編集する（角＝その点・中＝全体を動かす・外＝範囲選択のように新しく四角を引く）
	//画面のクリックを使うので、ステージでは一時停止中だけ（左クリックはふだん攻撃になるため）
	void UpdateHitboxEdit(const PlayableCharacter::BoneEditTarget& target, const BoneMotion& motion, bool isPaused);

	//【骨アニメ-4】判定の4点を1つ前へ戻す（画面での編集・骨に合わせる・数値の欄で変えた分）
	void PushHitboxUndo(ComboStepData* step);
	void UndoHitbox();

	//----- 【骨アニメ-追加④】道具の切り替え（画面の左ドラッグの意味）-----
	enum class BoneTool { Select, Rotate, Move, Scale, Hitbox };
	BoneTool m_tool = BoneTool::Select; //今の道具（ふだんは選択）
	bool IsHitboxTool() const { return m_tool == BoneTool::Hitbox; } //判定の道具か（今までの「判定を画面で編集する」の入と同じ意味）
	bool IsToolDragging() const { return m_toolDragging || m_boxSelecting; } //画面をドラッグ中か
	void DrawToolBar(BoneMotion* motion, bool isPaused);                     //道具の並びとキー 1〜5
	void UpdateBoneTool(const PlayableCharacter::BoneEditTarget& target, bool isPaused); //画面のクリック・ドラッグ（骨を選ぶ・回す・動かす・伸ばす）
	void BeginToolDrag(const PlayableCharacter::BoneEditTarget& target, const BoneMotion* motion, float footX, float footY); //回転・移動・大きさのドラッグを始める
	void SelectBonesReplace(const std::vector<std::string>& names);         //【追加①の仲間】選択を丸ごと置き換える（四角で囲んだ時）
	bool m_toolDragging = false;   //回転・移動・大きさのドラッグ中か
	bool m_boxSelecting = false;   //四角で囲んでいる最中か
	bool m_boxAdd = false;         //四角を始めた時に Ctrl を押していたか（足す）
	float m_toolPressX = 0.0f, m_toolPressY = 0.0f;         //押した所（画面のピクセル）
	float m_toolPressFootX = 0.0f, m_toolPressFootY = 0.0f; //押した所（姿の座標＝足元から見た位置・上が＋）
	float m_toolPivotX = 0.0f, m_toolPivotY = 0.0f;         //主の骨の根元（姿の座標）
	float m_toolAxisU[2] = { 1.0f, 0.0f };                  //大きさ：主の骨の向き（長さ1）
	bool m_toolUndoPushed = false; //このドラッグで、元に戻すの写しを取ったか
	std::string m_toolText;        //ドラッグ中に出す量の文字
	struct ToolStart
	{
		std::string name;          //骨の名前
		float rotate = 0.0f, moveX = 0.0f, moveY = 0.0f, scaleX = 1.0f, scaleY = 1.0f; //押した時の値
		float sign = 1.0f;         //回転の向きの符号（反転の骨組みでは −1）
		float inv[4]{};            //親の姿勢の逆（画面の動き → キーの移動）
		bool canMove = false;      //親の姿勢がつぶれていなければ true
	};
	std::vector<ToolStart> m_toolStart; //押した時の、動かす骨ごとの値
	bool m_hitboxFreeShape = false;       //【骨アニメ-4】自由な形（凸四角形）で編集するか。切＝長方形のまま（ふだん。設計判断ログ「台形化を見送り矩形のまま」）
	bool m_hitboxRejected = false;        //【骨アニメ-4】今のドラッグで、へこむ・ねじれる形を止めたか（画面に知らせる）
	int m_hitboxDrag = -1;                //ドラッグ中の物（-1＝無し・0〜3＝その角・4＝全体・5＝新しく四角を引く）
	float m_hitboxStartX = 0.0f, m_hitboxStartY = 0.0f; //押した所（足元から見た位置・ピクセル）
	std::array<Vector2, 4> m_hitboxBefore{};             //押した時の4点（全体を動かす時の元）
	struct HitboxUndo { ComboStepData* step; std::array<Vector2, 4> points; };
	std::vector<HitboxUndo> m_hitboxUndo; //判定の「1つ戻す」の記録（新しい物が後ろ）

	int m_charaIndex = -1;                  //【骨アニメ-4】今のキャラ番号（Act17 の段を引く）
	BoneSkeleton* m_skeleton = nullptr;     //【骨アニメ-4】今の骨組み（判定を合わせる時に、骨の位置を求める）
	int m_assistPoint = 1;                  //【骨アニメ-4】合わせる所（0＝根元・1＝先・2＝真ん中）

	bool m_open = false;             //窓が開いているか
	bool m_inDedicatedScene = false; //【詳細シーン】専用シーンの中で使っているか
	bool m_requestDetail = false;    //【詳細シーン】「詳細」が押された
	std::string m_requestedTalk;     //【表情の導線】選ぶように頼まれた会話の動き（空＝無し）
	std::string m_charaKey;          //今のキャラ（替わったら、選択・元に戻すの記録を捨てる）
	int m_motionIndex = -1;          //今の動きの番号（-1＝無い）
	int m_frame = 0;                 //今のフレーム
	bool m_playing = false;          //再生中か
	float m_playTime = 0.0f;         //再生で、まだフレームに直していない時間（秒）
	static constexpr float kFrameSeconds = 1.0f / 60.0f; //1フレームの長さ（ゲームの固定ステップと同じ）
	std::string m_selectedBone;      //選んでいる骨のうち、主の骨（最後にクリックした1本。空＝何も選んでいない）
	std::vector<std::string> m_selectedBones; //【骨アニメ-追加①】選んでいる骨すべて（選んだ順。主の骨も入る。同じ名前は入れない）
	bool m_moveTogether = false;     //【骨アニメ-追加①】つまみで、選んだ骨をまとめて動かすか（切＝主の骨だけ）
	bool m_dragGroup = false;        //【骨アニメ-追加①】選んでいる骨のキーを、まとめて動かしているか（◆ のドラッグ）
	bool m_contextIsSlot = false;    //【骨アニメ-追加①】右クリックのメニューを出したキー：枠の行か
	std::string m_contextName;       //【骨アニメ-追加①】　　〃　　：行の名前（骨・枠）
	int m_contextFrame = 0;          //【骨アニメ-追加①】　　〃　　：フレーム

	//----- 【骨アニメ-追加②】表示（保存しない・窓を閉じたら戻す） -----
	std::unordered_set<std::string> m_hiddenBones; //隠した骨の名前
	std::unordered_set<std::string> m_hiddenSlots; //隠した枠の名前（R_ を外した形）
	bool m_showBoneLines = true;     //「骨の線」
	bool m_showImages = true;        //「絵」
	float m_imageAlpha = 1.0f;       //「絵の濃さ」（今の姿だけ）
	char m_treeFilter[64] = "";      //名前で絞る欄
	//木の下ごしらえ（毎フレーム、骨組みから作り直す）
	std::vector<std::vector<int>> m_treeChildren; //骨の番号 → 子の骨の番号
	std::vector<std::vector<int>> m_treeSlots;    //骨の番号 → 付いている枠の番号
	std::vector<bool> m_treeVisible;              //絞っている時：骨の行を出すか
	std::vector<bool> m_treeSlotVisible;          //絞っている時：枠の行を出すか
	bool m_treeFiltering = false;                 //名前で絞っているか
	BoneCurve m_keyCurve = BoneCurve::Linear; //新しく打つキーの補間
	bool m_dirty = false;            //保存していない変更があるか

	std::vector<std::vector<BoneMotion>> m_undo; //元に戻す（古い順）
	std::vector<std::vector<BoneMotion>> m_redo; //やり直し

	//時間軸で ◆ をドラッグ中か（【骨アニメ-3b】骨の行か枠の行か）
	bool m_draggingKey = false;
	bool m_dragIsSlot = false;
	std::string m_dragBone;
	int m_dragFromFrame = 0;

	//【骨アニメ-3b】選んでいる枠のうち、主の枠（R_ を外した名前。空＝何も選んでいない）
	std::string m_selectedSlot;
	std::vector<std::string> m_selectedSlots; //【骨アニメ-追加⑤】選んでいる枠すべて（R_ を外した名前・選んだ順。主の枠も入る）
	std::vector<std::string> m_treeSlotOrder;      //【骨アニメ-追加⑤】木で見えている絵の行の名前（前のフレームで集め終えた物。木の Shift の範囲に使う）
	std::vector<std::string> m_treeSlotOrderBuild; //【骨アニメ-追加⑤】このフレームで集めている途中の物

	//----- 【骨アニメ-追加⑤】枠の選択（骨と同じ決まり：主と並びは、この小関数の中だけで一緒に変える）-----
	bool IsSlotSelected(const std::string& key) const;
	void SelectOnlySlot(const std::string& key);
	void ToggleSlot(const std::string& key);
	void MakePrimarySlot(const std::string& key);
	void SelectSlotRange(const std::vector<std::string>& order, const std::string& key);
	void SelectAllSlots(const BoneSkeletonSetup& setup);
	void ClearSlotSelection();

	//【骨アニメ-3b】オニオンスキン（前後何フレームの姿を薄く重ねるか）
	bool m_onion = false;
	int m_onionFrames = 4;

	//【骨アニメ-3b】姿勢のコピー（骨の名前 → その時点の値）。★static★：動き・キャラを替えても貼れるように（決めポーズの使い回し）
	struct PoseValue
	{
		float rotate = 0.0f;
		float moveX = 0.0f, moveY = 0.0f;
		float scaleX = 1.0f, scaleY = 1.0f;
	};
	static std::unordered_map<std::string, PoseValue> s_poseClipboard;

	//【骨アニメ-追加③】範囲のコピー。フレームは範囲の始めから数えた値で持つ
	struct RangeClipboard
	{
		int length = 0;                                     //範囲の長さ（終わり − 始め）
		std::unordered_map<std::string, BoneTimeline> bones; //骨の名前 → 範囲の中のキー（動きと同じ形）
		std::unordered_map<std::string, SlotTimeline> slots; //【骨アニメ-追加⑤】枠の名前（R_ を外した形）→ 範囲の中の絵・表示順のキー（枠を選んでいる時だけ）
	};
	static RangeClipboard s_rangeClipboard; //★static★：動き・キャラを替えても貼れるように（姿勢のコピーと同じ）
	int m_rangeStart = 0;          //【骨アニメ-追加③】範囲（フレーム・両端を含む）
	int m_rangeEnd = 0;
	bool m_rangeVisible = false;   //範囲を出しているか（帯を描き、範囲のコピーを押せる）
	bool m_rangeDragging = false;  //時間軸で Shift+ドラッグ中か
	int m_rangeAnchor = 0;         //Shift+ドラッグで押した所のフレーム

	//【骨アニメ-追加③】写す骨（選んでいれば選んだ骨／何も選んでいなければキーのある骨全部）。姿勢のコピーと範囲のコピーの共通の決まり
	std::vector<std::string> CopyTargetBones(const BoneMotion& motion) const;

	//【骨アニメ-3b】他のキャラの動きの取り込み
	std::vector<std::string> m_importCharas; //取り込める子（_Motion.json がある子）
	int m_importCharaIndex = -1;             //選んでいる子
	BoneMotionSet m_importSet;               //選んだ子の動き（読んだもの）
	int m_importMotionIndex = 0;             //選んでいる動き

	//「新しい動き」の入力
	int m_newActionIndex = 0;
	int m_newStep = 0;
	char m_newTalkName[64] = "Normal"; //【St7 骨の立ち絵】会話の動きの名前

	//元に戻すの記録の上限
	static constexpr std::size_t kMaxUndo = 50;
};
