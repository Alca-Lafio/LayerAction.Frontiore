#include "../../../headerFolder/mainHeader/Effect/TemporaryMarkDrawer.h"
#include "../../../headerFolder/System/constantFile.h" //PANEL_PATH・GRID_CELL_SIZEを使うために必要

void TemporaryMarkDrawer::Init(void) {
	//白の板（Panel.png）で初期化する。色は描くたびに付ける
	m_panel.Init(PANEL_PATH);
}

void TemporaryMarkDrawer::Uninit(void) {
	m_panel.Uninit();
}

void TemporaryMarkDrawer::Draw(const Vector3& pos, const Vector4_ColorCode& color, float sizeCells) {
	//マス → ピクセルへ変換する（Zは既に描画Zなのでそのまま）
	const Vector3 pixelPos = MakeFloat3(pos.x * GRID_CELL_SIZE, pos.y * GRID_CELL_SIZE, pos.z);
	const Vector3 pixelSize = MakeFloat3(sizeCells * GRID_CELL_SIZE, sizeCells * GRID_CELL_SIZE, 0.0f);

	//1つの板を使い回して描く（スタンプ方式）
	m_panel.SetColor(color);
	m_panel.SetPos(pixelPos);
	m_panel.SetSize(pixelSize);
	m_panel.Draw();
}
