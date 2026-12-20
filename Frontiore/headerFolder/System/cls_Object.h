#pragma once
#include "Vector.h"
#include <string>

#include "Renderer.h" //プロトタイプ宣言
#include "Texture.h" //テクスチャ読み込み
#include "constantFile.h"

//オブジェクトクラスに更に色々なものを追加したver
//大本を仮想関数などで変更するのはちょっと遠慮したかった

//int8_t ColorCodeChanger(const char& code16);

class cls_Object {

public:
	//左上から何段目を切り抜いて表示するか
	float numU = 0, numV = 0;
	//画像表示のカウント
	float uvnum = 0;

	//デフォルト値はプロトタイプ宣言時にのみ、デフォ値変数は右詰
	virtual HRESULT Init(const char* imgname, int sx = 1, int sy = 1); //初期化
	virtual HRESULT Init(std::string imgname, int sx = 1, int sy = 1); //初期化(string対応)
	virtual void Draw(); //描画

	//指定したSRVで描画する（第10週-M2）
	//srvがnullptrでなければそれを使い、nullptrなら自前のテクスチャ(m_pTextureView)で描く
	//引数のSRVは保持しない・Release()しない（所有者は呼び出し側のまま）
	//既存のDraw()は、この関数をm_pTextureView付きで呼ぶだけに差し替えてある
	//★virtualにはしない（外部からSRVを都度渡す使い方のため、オーバーライドの対象にしない）
	void DrawWithTexture(ID3D11ShaderResourceView* srv);

	//自前の画像のSRVを読み取り専用で返す（第11週-M1）
	//パレットの右パネル等、他クラスがサムネイル描画のためだけにSRVを覗きたい場面向け
	//所有権は渡さない：戻り値をRelease()しないこと（所有者はこのcls_Objectのまま）
	ID3D11ShaderResourceView* GetTextureSRV() const { return m_pTextureView; }

	virtual void Uninit(); //終了

	virtual void SetPos(Vector3 pos = { 0.0f,0.0f,0.0f }); //デフォルトは原点、中心値
	virtual void SetSize(Vector3 size = { SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f }); //バックグラウンド画像の処理
	virtual void SetObjPos(objPos inPos = { .start = MakeFloat2(0.0f,0.0f), .end = MakeFloat2(SCREEN_WIDTH,SCREEN_HEIGHT) }); //二次元限定だぞ

	virtual void SetAngle(float angle = 0); //デフォルトは０

	virtual void SetColor(Vector4 color = { 1.0f,1.0f,1.0f,1.0f }); //デフォルトは白
	virtual bool SetColor(Vector4_ColorCode color); //デフォルトは白
	virtual bool SetColor(const char* colorCode); //デフォルトは白
	virtual void SetColor(const char* colorCode, float alpha); //デフォルトは白
	virtual bool SetColor(const char* colorCode, uint8_t alpha); //デフォルトは白
	virtual void SetColor(const std::string colorCode); //デフォルトは白
	virtual void SetColor(const std::string colorCode, float alpha); //デフォルトは白
	virtual bool SetColor(const std::string colorCode, uint8_t alpha); //デフォルトは白
	virtual void SetColor_HSV(void); //色相、彩度、明度をセット（色をセットしたタイミングでのみ実行）

	//色設定
	virtual void SetColor_achromatic(char color);//無彩色限定の設定（//黒、白、灰の三つのみ実装済み）
	virtual void SetColor_achromatic(uint8_t color);//無彩色限定の設定（カラーコード）
	virtual void SetColor_Reverse(Vector4_ColorCode color, bool fixed = false, bool alpha = false); //色反転
	virtual void SetColor_Complementary();//補色計算

	virtual void SetColor_HSV(int Hue, int Saturation, int Value); //HSVでの入力方法
	virtual void SetColor_HSV(int Hue, int Saturation, int Value, uint8_t alpha); //HSVでの入力方法（alphs値２５５）

	virtual Vector3 GetPos(void) const; //座標をゲット
	virtual Vector3 GetSize(void) const; //大きさをゲット
	virtual objPos GetObjPos(void) const;
	virtual float GetAngle(void) const; //角度をゲット

	virtual Vector4 GetColor_float(void) const; //色をゲット
	virtual Vector4_ColorCode GetColor_int(void) const; //色をゲット
	virtual std::string GetColorCode(void) const; //色をゲット

	virtual Vector2 GetUV(void) const; //uv座標をゲット
	virtual float GetUVnum(void) const; //表示のカウントをゲット

	virtual uint8_t GetGrayBrightness(void) const; //グレースケール化後の輝度値の取得

	virtual int GetHue(void) const; //色相をゲット
	virtual int GetSaturation(void) const; //彩度をゲット
	virtual int GetValue(void) const; //明度をゲット

	virtual void SetUV(Vector4 uv); //uvの個別設定

	//【第16週-M2】板の見せ方B（足元を軸にカメラへ起こす）を希望するか（既定 false＝A：垂直に立てたまま）
	//★希望するだけ★：実際に起こすのは「透視投影で描いている かつ F8で B を選んでいる」時だけ（DrawWithTexture() で判断）
	//今はプレイヤーの立ち絵とアニメーションのコマだけが true にする
	void SetWantsBillboard(bool wantsBillboard) { m_wantsBillboard = wantsBillboard; }

private:
	// 頂点データを決める
	//0 1
	//2 3
	Vertex m_vertexList[4] =
	{
		// x y z r g b a u v
	{ -0.5f,  0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f },  // 0番目の頂点座標　{ x, y, z }
	{  0.5f,  0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f },  // 0番目の頂点座標　{ x, y, z }
	{ -0.5f, -0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f },  // 2番目の頂点座標
	{  0.5f, -0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f },  // 1番目の頂点座標
	};

	//座標
	DirectX::XMFLOAT3 m_pos = { 0.0f,0.0f,0.0f };
	//大きさ
	DirectX::XMFLOAT3 m_size = { 100.0f,100.0f,100.0f };
	//角度
	float m_angle = 0.0f;
	//【第16週-M2】板の見せ方Bを希望するか（SetWantsBillboard() で設定）
	bool m_wantsBillboard = false;
	//色
	DirectX::XMFLOAT4 m_color = { 1.0f,1.0f,1.0f,1.0f };

	// 頂点バッファ
	ID3D11Buffer* m_pVertexBuffer = nullptr;
	// テクスチャ用変数
	ID3D11ShaderResourceView* m_pTextureView = nullptr;

	//テクスチャが縦横に何分割されているか
	int m_splitX = 1;
	int m_splitY = 1;

	uint8_t num_grayCode = 0;
	//float flt_Saturation = 0;
	int int_Hue = 0;
	int int_Saturation = 0;
	int int_Value = 0;
	bool HSVChecker = false;


};



/*
エディタ起動時に、cls_Objectを1個だけ用意してInit("asset/image/ui/Panel.png")を1回呼ぶ
描画時に、vecBD_BlockDataListの中身を全部チェックして、空白(0)じゃない場所ごとにSetPos()で位置を変えてDraw()を呼び直す（同じテクスチャ・同じ頂点バッファを使い回す）
	　なんてことが出来るらしい

cls_Objectが内部で持っているものを整理すると、

頂点バッファ（m_pVertexBuffer）：「-0.5〜0.5の正方形」という形そのもののデータ。これはInit()の時に1回作ったら、位置を変えても再利用できる（形は変わらないので）
テクスチャ（m_pTextureView）：「Panel.pngの画像データ」そのもの。これもInit()で1回読み込んだら使い回せる
m_pos（座標）：これはDraw()が呼ばれるたびに、その時点の値を見て「今どこに置くか」の行列を毎回組み立て直している

つまりDraw()は、**「今のm_posを見て、その場所用の変換行列を作って、既存の形とテクスチャに適用して1回描画する」**という処理をしているだけです。なので、
SetPos(位置A) → Draw()  // 位置Aに1回描画
SetPos(位置B) → Draw()  // 同じ形・同じテクスチャのまま、位置Bにもう1回描画
SetPos(位置C) → Draw()  // さらに位置Cにも
というふうに、**「同じ絵（形＋テクスチャ）を、位置だけ変えて何度もスタンプみたいに押す」**ことができます。これはゲーム開発では「スプライト」や「タイル」の描画で本当によく使われる、ごく一般的なやり方です（今回で言えば、Panel.pngという同じハンコを、置かれているマスの数だけペタペタ押していくイメージです）。
なので「実は特殊な裏技を使う」わけではなく、cls_Objectの設計上、元々そういう使い方ができるようになっていた、というのが正確なところです。
（補足：とはいえDraw()1回ごとにGPUへの「描画命令」は発生するので、置かれているブロック数が数千個とかになってくると、それはそれで別の最適化（インスタンス描画等）が要る場面も出てきますが、それは今回の規模（最大でも数千マス程度）ではまだ気にしなくて良いレベルです）

*/