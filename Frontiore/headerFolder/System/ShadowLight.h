#pragma once
#include <DirectXMath.h> //XMMATRIX（光のカメラの行列）
#include "Renderer.h"    //ShadowReceiveParams

class cls_Camera;

//【課題】落ち影：光の値を1か所にまとめた物と、光のカメラの行列を作る関数
//・光は平行光（光のカメラは正射影）。向きは「真上寄りで、手前から奥へ少し斜め」（影が着地点・どのレイヤーかを示す＝ピラー②）
//・光のカメラは、ゲームのカメラが見ている所を中心に付いて動く
//・値は Debug の窓「開発用の調整」の「影」「光」「空」タブで動かせる（Release は初期値のまま）
namespace ShadowLight
{
	//光と影の値（初期値は動画で見栄えがよく、遊びの情報としても読める値。数値は調整して決める）
	struct Settings
	{
		bool shadowEnabled = true;   //影を出すか
		int pcfRadius = 2;           //ぼかしの広さ（0＝授業と同じくっきり／1＝3×3／2＝5×5）
		float bias = 0.0015f;        //比べる深さを手前に寄せる量（縞模様＝シャドウアクネを防ぐ）
		float darkness = 0.55f;      //影の中の明るさ（0.55 なら 55%）
		float elevationDeg = 65.0f;  //光の高さ（地面からの角度。90 で真上）
		float yawDeg = 15.0f;        //光の横の向き（0 で真っすぐ奥へ。＋で右寄り）
		float areaSize = 2600.0f;    //光のカメラが覆う広さ（ピクセル。シャドウマップ 1辺に入る広さ）
		float distance = 3000.0f;    //光のカメラを、見ている所からどれだけ離すか（ピクセル）
		bool skyDomeEnabled = true;  //スカイドームを出すか（切なら今までの2Dの背景）
		bool showShadowMap = false;  //Debug の窓にシャドウマップの絵を出すか
	};

	//今の値（どこからでも読める。書くのは Debug の窓「開発用の調整」だけ）
	Settings& Get(void);

	//このフレームの光のカメラ（ビュー・正射影）と、影を受ける時の行列を作る
	//camera：ゲームのカメラ（見ている所と、今のビュー行列を使う）
	//★影の描き込みを始める前に呼ぶこと★（描き込みの間は camera のビュー行列が光のカメラに替わるため）
	void BuildMatrices(const cls_Camera& camera, DirectX::XMMATRIX& outLightView, DirectX::XMMATRIX& outLightProj, DirectX::XMMATRIX& outViewToLight);

	//【エディタの影の目安】光が1ピクセル下へ進む間に、横へ何ピクセル進むか（＋で右）。正面図での影のずれに使う
	float HorizontalShiftPerDrop(void);

	//影を受ける時にピクセルシェーダーへ送る値を作る
	ShadowReceiveParams MakeReceiveParams(void);

	//【ツールの共通の土台】窓は開かず、タブの中身だけを描く（窓とタブは ToolUi::DrawTabWindow が作る）
	//Debug の窓「開発用の調整」のタブ。Debug ビルドだけ中身がある
	void DrawShadowTab(void); //「影」タブ
	void DrawLightTab(void);  //「光」タブ
	void DrawSkyTab(void);    //「空」タブ
}
