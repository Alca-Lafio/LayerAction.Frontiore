#include "../../headerFolder/mainHeader/AssetColliderCalculator.h"
#include "../../headerFolder/System/constantFile.h"   //GRID_CELL_SIZEを使うために必要
#include "../../headerFolder/System/ConsoleLogger.h"  //ログ出力のために必要

InitialColliderResult CalculateInitialCollider(int imageWidth, int imageHeight) {

	//戻り値。デフォルト値のままなら「未計算」状態を表す
	InitialColliderResult result;

	//不正な値（0以下、-1を含む）が来た場合は、計算せずデフォルトのまま返す
	//（GetImagePixelSize失敗時の-1や、万が一の0以下の値をここでまとめてガードする）
	if (imageWidth <= 0 || imageHeight <= 0) {
		ConsoleLogger::LogF("[ColliderCalc] 不正な画像サイズのため、コライダー計算をスキップしました（width={}, height={}）", imageWidth, imageHeight);
		return result;
	}

	//ピクセルサイズを、抽象単位（1.0=1マス）に変換する
	//GRID_CELL_SIZEはfloat型のため、ここは自動的に浮動小数点の割り算になる
	result.sizeX = imageWidth / GRID_CELL_SIZE;
	result.sizeY = imageHeight / GRID_CELL_SIZE;

	//オフセットは常に0.0fで固定（意図して0にしていることをコード上に残しておく）
	result.offsetX = 0.0f;
	result.offsetY = 0.0f;

	//計算成功のログを出しておく
	ConsoleLogger::LogF("[ColliderCalc] コライダー初期値を計算しました（sizeX={:.4f}, sizeY={:.4f}）", result.sizeX, result.sizeY);

	return result;
}