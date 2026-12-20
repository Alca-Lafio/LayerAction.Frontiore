#pragma once
#include "Vector.h"
#include <string>

#include "Renderer.h" //Vertex構造体、ConstBuffer、SAFE_RELEASE
#include "Texture.h"  //テクスチャ読み込み
#include "constantFile.h" //GRID_CELL_SIZE、CUBE_LIGHT_*

//地形ブロック描画用の立方体クラス（第13週-M1）
//
//★cls_Objectを継承していない★
//理由：
//　・cls_Objectの頂点リスト（m_vertexList[4]）がprivateであり、派生クラスから差し替えられない
//　・Draw()の中身がprivateメンバに全面依存しており、オーバーライドしても全て書き直しになる
//　・numU/numV/uvnumがpublicメンバであり、継承すると
//　　「立方体では使ってはいけないものが、使える状態で見える」
//　・SetColorのオーバーロード8種・HSV・補色計算など、立方体に不要な機能が全てついてくる
//
//踏襲するのはリソース管理の作法のみ
//（Init()で頂点バッファとテクスチャを作り、Uninit()でSAFE_RELEASE、
//　1インスタンスをスタンプ方式で使い回す）
class cls_TerrainCube {

public:
	//初期化。シグネチャはcls_Objectと同じ形にしている
	//（第10週でSRVキャッシュを導入する際、改修の形が揃うようにするため）
	HRESULT Init(const char* imgname);
	HRESULT Init(std::string imgname);

	//描画
	void Draw();

	//指定したSRVで描画する（第10週-M2）
	//srvがnullptrでなければそれを使い、nullptrなら自前のテクスチャ(m_pTextureView)で描く
	//（第11週-M5：自前も空なら、Rendererの欠損用の画像で描く）
	//引数のSRVは保持しない・Release()しない。virtualにはしない
	//中身は「全6面を単位行列のUVで描く」＝DrawWithTextureFaces(srv, 0, INDEX_COUNT_ALL, 単位行列)
	void DrawWithTexture(ID3D11ShaderResourceView* srv);

	//========================================================================
	//第11週-M5（M5-11）：面を選んで、UV変換付きで描く
	//========================================================================

	//面の番号（BuildVertexList()で頂点を並べた順。この順番でインデックスバッファも並んでいる）
	//1面＝4頂点・6インデックスなので、面Nのインデックスは N*6 から6個
	enum CubeFace : unsigned int {
		Face_Front = 0,  //正面（-Z側。カメラに一番近い面）
		Face_Back = 1,   //背面（+Z側）
		Face_Top = 2,    //上面（+Y側）
		Face_Bottom = 3, //下面（-Y側）
		Face_Right = 4,  //右面（+X側）
		Face_Left = 5,   //左面（-X側）
	};

	//1面あたりのインデックス数（2三角形×3頂点）と、全面のインデックス数（6面×6）
	static constexpr unsigned int INDEX_COUNT_PER_FACE = 6;
	static constexpr unsigned int INDEX_COUNT_ALL = INDEX_COUNT_PER_FACE * 6;

	//指定した面の番号から、インデックスバッファ上の開始位置を返す
	static constexpr unsigned int IndexStartOfFace(CubeFace face) { return static_cast<unsigned int>(face) * INDEX_COUNT_PER_FACE; }

	//インデックスの範囲（startIndexからindexCount個）だけを、指定したUV変換行列で描く
	//srv         ：貼るテクスチャ（DrawWithTextureと同じ扱い。nullptrなら自前→欠損用の順で代替）
	//startIndex  ：インデックスバッファ上の開始位置（IndexStartOfFace()で求める）
	//indexCount  ：描くインデックスの個数（面の数×INDEX_COUNT_PER_FACE）
	//uvTransform ：UV変換行列（転置前の行列を渡す。中で既存の行列と同じく転置して定数バッファへ入れる）
	//              切り抜き（cropU0～U1・V0～V1）は「拡大(U1-U0, V1-V0)×移動(U0, V0)」の行列にして渡す
	//★面を分けて描くと、1ブロックにつき描画命令が増える。正方形の画像（大多数）は切り抜きが無いので、
	//　呼び出し側はsquarePairAxisがNoneならDrawWithTexture()で1回にまとめること★
	void DrawWithTextureFaces(ID3D11ShaderResourceView* srv, unsigned int startIndex, unsigned int indexCount, const DirectX::XMMATRIX& uvTransform);

	//終了
	void Uninit();

	//座標をセットする（ピクセル単位）
	void SetPos(Vector3 pos = { 0.0f, 0.0f, 0.0f });

	//大きさをセットする（ピクセル単位）
	//★Z成分に必ず非0の値を渡すこと★
	//立方体の頂点Zは-0.5〜+0.5の範囲にあるため、Zスケールに0を掛けると
	//全頂点のZが0になり、立方体が潰れて板になる。
	//見た目は「板ポリが描かれている」だけなので一見それらしく見えてしまい、
	//「3D化したのに立体に見えない」という症状で出る
	void SetSize(Vector3 size = { GRID_CELL_SIZE, GRID_CELL_SIZE, GRID_CELL_SIZE });

	//色をセットする（定数バッファ経由。レイヤーごとの減衰やアウトラインの黒に使う）
	void SetColor(Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f });

	//頂点カラーの陰影を無効にする（全面1.0にする）
	//背面法アウトラインの殻で使用する。
	//陰影入りの頂点バッファを殻に流用すると、定数バッファ色が黒以外のとき
	//（＝奥レイヤーのアウトラインを減衰色にするとき）に
	//アウトラインの色が面ごとにバラバラになるため
	void SetFlatVertexColor(bool isFlat) { m_isFlatVertexColor = isFlat; }

	Vector3 GetPos(void) const;
	Vector3 GetSize(void) const;

private:

	//頂点データを構築する（Init()から呼ばれる）
	void BuildVertexList(void);

	//24頂点（6面 × 4頂点）
	//★8頂点＋インデックス共有方式では、面ごとに色もUVも変えられないため採用しない★
	//角の頂点を面ごとに重複して持つことで、面ごとの明るさとUVを個別に設定できる
	Vertex m_vertexList[24] = {};

	//インデックス（6面 × 2三角形 × 3頂点 = 36）
	//RendererDrawStart()でTRIANGLESTRIPが設定されているが、
	//24頂点の立方体はストリップでは描けないため、TRIANGLELISTへ切り替えて描画する
	unsigned short m_indexList[36] = {};

	//頂点カラーの陰影を無効にするか（アウトラインの殻用）
	bool m_isFlatVertexColor = false;

	//座標（ピクセル単位）
	DirectX::XMFLOAT3 m_pos = { 0.0f, 0.0f, 0.0f };

	//大きさ（ピクセル単位）
	//★デフォルトはcls_Objectの{100,100,100}や{SCREEN_WIDTH,SCREEN_HEIGHT,0}ではなく、
	//　1マス分の立方体にしている。SetSize()を呼び忘れても成立するように★
	DirectX::XMFLOAT3 m_size = { GRID_CELL_SIZE, GRID_CELL_SIZE, GRID_CELL_SIZE };

	//色（定数バッファへ渡す）
	DirectX::XMFLOAT4 m_color = { 1.0f, 1.0f, 1.0f, 1.0f };

	//頂点バッファ
	ID3D11Buffer* m_pVertexBuffer = nullptr;

	//インデックスバッファ
	ID3D11Buffer* m_pIndexBuffer = nullptr;

	//テクスチャ用変数
	ID3D11ShaderResourceView* m_pTextureView = nullptr;
};
