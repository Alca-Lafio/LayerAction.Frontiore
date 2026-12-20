#pragma once
#include "../RootGameData.h"
#include "../BoneSkeleton.h"          //骨組み（このシーンが自分で持つ）
#include "../BoneMotion.h"            //動き（このシーンが自分で持つ）
#include "../BoneAnimEditorWindow.h"  //ステージの F3 と同じエディタの窓

//【骨アニメ 詳細シーン】骨アニメ専用のシーン（開発用）
//・左にエディタの窓、右にキャラを整数倍で大きく描いたプレビュー（ゲームのカメラ・入力とぶつからない）
//・キャラは26人から選べる。向き（右・左）と拡大率を切り替えられる
//・入口：タイトルの F3（Debug）、ステージの F3 エディタの「アニメーション設定：詳細」ボタン
//・出口：「戻る」ボタン・F3 で入ってきたシーンへ（T はいつも通りタイトルへ）
//エディタの窓は、ステージの F3 と同じ物（BoneAnimEditorWindow）を使う。どちらで直しても同じファイル（<キャラ名>_Motion.json）に保存される
class sceneBoneAnim : public RootGameData {

public:
	void Init(void);	//初期化
	void Update(void);	//更新（固定ステップ）
	void Draw(void);	//描画
	void Uninit(void);	//終了

	void SceneTrans(void);                //入ってきた時
	void SceneTrans_After(void) override; //出て行く時

	//入る前に、どの子で開くか・どこへ戻るかを決める（ステージ・タイトルが呼ぶ）
	static void RequestOpen(int charaIndex, SceneID returnScene) { s_requestedChara = charaIndex; s_returnScene = returnScene; s_requestedTalk.clear(); }

	//【表情の導線】ストーリーエディタの表情から：この子の、この会話の動き（Talk_<名前>）を開いて入る（無ければ足す）
	static void RequestOpenTalk(int charaIndex, const std::string& talkName, SceneID returnScene) { s_requestedChara = charaIndex; s_returnScene = returnScene; s_requestedTalk = talkName; }

private:
	//キャラを読み直す（骨組みと動き）
	void LoadChara(int charaIndex);

	//右側の操作（キャラ選び・向き・拡大・戻る）の小さな窓
	void DrawPreviewControls(void);

	//入ってきたシーンへ戻る
	void GoBack(void);

	//----- 【骨アニメ-1.6】骨組みモード（関節の位置を直す） -----
	//左の窓：骨の一覧と、選んだ関節の位置・向き。保存・読み直し・推し量った値に戻す
	void DrawRigPanel(void);

	//右のプレビュー：関節の点を出し、左ドラッグで位置・中ボタンドラッグで向きを直す（【プレビューの拡大・移動】右ドラッグから移した）
	void UpdateRigMouse(void);

	//----- 【プレビューの拡大・移動】ホイール＝マウスの所を中心に拡大（整数倍）・右ドラッグ＝画面を動かす（動き・骨組みの両方のモード）-----
	void UpdatePreviewCamera(float baseFootX, float baseFootY);
	float m_panX = 0.0f, m_panY = 0.0f; //足元の、ふだんの位置からのずれ（画面の座標・上が＋）
	bool m_panDragging = false;         //右ドラッグで画面を動かしている途中か
	bool m_wildSway = false;            //【あらぶりモード】入なら、画面を動かした勢いも揺れものに渡す（キャラを振り回して揺れの強さを確かめる遊び兼確認用）

	//直したまま離れる時（戻る・キャラ替え）に保存する
	void SaveRigIfDirty(void);

	//【PSD の確認】PSD を読んだ時に気付いたことの窓（右下）。関節の行を押すと、骨組みモードでその骨を選ぶ
	void DrawPsdReportWindow(void);
	bool m_showPsdReport = false;

	bool m_rigMode = false;          //骨組みモードか（false＝動きのエディタ）
	bool m_rigDirty = false;         //関節を直して、まだ保存していないか
	std::string m_rigSelected;       //選んでいる骨
	int m_rigDragButton = -1;        //ドラッグ中のボタン（-1＝していない・0＝左＝位置・2＝中＝向き。ImGui のボタンの番号）
	float m_rigGrabDX = 0.0f, m_rigGrabDY = 0.0f; //左ドラッグ：つかんだ点と関節のずれ（つかんだ瞬間に関節が跳ばないように）

	BoneSkeleton m_skeleton;          //骨組み
	BoneMotionSet m_motions;          //動き
	BoneAnimEditorWindow m_editor;    //エディタの窓
	int m_charaIndex = -1;            //今の子（Character::CharactersID の番号）
	std::string m_charaKey;           //今の子の名前（"CAESIUS" など）
	bool m_facingRight = true;        //プレビューの向き
	int m_scale = 4;                  //プレビューの拡大率（整数にしてドットの粒をそろえる）

	cls_Object m_panel;               //背景・足元の線に使う白い板
	bool m_panelLoaded = false;

	static int s_requestedChara;      //次に開く子（-1＝CAESIUS）
	static std::string s_requestedTalk; //【表情の導線】次に開く会話の動き（空＝頼まれていない）
	static SceneID s_returnScene;     //戻り先

	//窓の幅（画面の横に対する割合）。左がエディタ、右がプレビュー
	static constexpr float kEditorWidthRatio = BoneAnimEditorWindow::kDedicatedWidthRatio;
};
