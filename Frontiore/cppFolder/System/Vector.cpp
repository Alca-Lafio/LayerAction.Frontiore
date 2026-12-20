#include "../../headerFolder/System/Vector.h"
#include "../../headerFolder/System/Renderer.h"

#include "../../headerFolder/System/constantFile.h"

//Vectorの構造体を先んじて作っておくためのファイルの関数の内部の宣言場所
//というか、「RootGameData.h」と「Character.h」で万が一にも循環参照にならないようにするための場所

//原点座標の変換

Vector2 CenterToUpleft(Vector2 Center) {
	//高さだけ反転させる必要がある
	//左上原点と中央原点では、y値の上昇値が反転するので
	Center.y *= -1;

	//ウィンドウサイズの半分を足す
	Center.x += (SCREEN_WIDTH * 0.5f);
	Center.y += (SCREEN_HEIGHT * 0.5f);

	return Center;
}

Vector2 UpleftToCenter(Vector2 UpperLeft) {

	//ウィンドウサイズの半分を削る
	UpperLeft.x -= (SCREEN_WIDTH * 0.5f);
	UpperLeft.y -= (SCREEN_HEIGHT * 0.5f);

	//高さだけ反転させる必要がある(上がマイナスではないので)
	UpperLeft.y *= -1;

	return UpperLeft;
}

//☆Vector2
//★Vector2とVector2
Vector2 Vector2::operator+(const Vector2& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x + arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator-(const Vector2& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x - arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator*(const Vector2& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x * arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator/(const Vector2& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれ個別に0除算ガードを通す(成分ごとに割る数が違うため)
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	ret.x = this->x / safeX; //安全な値で除算
	ret.y = this->y / safeY;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator%(const Vector2& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2& Vector2::operator+=(const Vector2& arg) {
	this->x += arg.x; //自分自身の成分と引数の成分を加算
	this->y += arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator-=(const Vector2& arg) {
	this->x -= arg.x; //自分自身の成分と引数の成分を加算
	this->y -= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator*=(const Vector2& arg) {
	this->x *= arg.x; //自分自身の成分と引数の成分を加算
	this->y *= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator/=(const Vector2& arg) {
	//x成分・y成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	this->x /= safeX; //安全な値で除算
	this->y /= safeY;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator%=(const Vector2& arg) {
	Vector2 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	this->x = ret.x;
	this->y = ret.y;
	return *this; //戻り値として自身の参照を返す
}

bool Vector2::operator<(const Vector2& arg) const {
	//if (this->x != arg.x) { return this->x < arg.x; }
	//return this->y < arg.y;
	return ((this->x < arg.x) && (this->y < arg.y));
}

bool Vector2::operator>(const Vector2& arg) const {
	//return arg < *this;
	return ((this->x > arg.x) && (this->y > arg.y));
}

bool Vector2::operator<=(const Vector2& arg) const {
	//return !(arg < *this);
	return ((this->x <= arg.x) && (this->y <= arg.y));
}

bool Vector2::operator>=(const Vector2& arg) const {
	//return arg <= *this;
	return ((this->x >= arg.x) && (this->y >= arg.y));
}

bool Vector2::operator==(const Vector2& arg) const {
	//return *this <= arg && arg >= *this;
	return ((this->x == arg.x) && (this->y == arg.y));
}

bool Vector2::operator!=(const Vector2& arg) const {
	//return !(*this == arg);
	return ((this->x != arg.x) && (this->y != arg.y));
}


//★Vector2とVector3
Vector2 Vector2::operator+(const Vector3& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x + arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator-(const Vector3& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x - arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator*(const Vector3& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x * arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator/(const Vector3& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれ個別に0除算ガードを通す(Vector3側のz成分は使わない)
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	ret.x = this->x / safeX; //安全な値で除算
	ret.y = this->y / safeY;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator%(const Vector3& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2& Vector2::operator+=(const Vector3& arg) {
	this->x += arg.x; //自分自身の成分と引数の成分を加算
	this->y += arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator-=(const Vector3& arg) {
	this->x -= arg.x; //自分自身の成分と引数の成分を加算
	this->y -= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator*=(const Vector3& arg) {
	this->x *= arg.x; //自分自身の成分と引数の成分を加算
	this->y *= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator/=(const Vector3& arg) {
	//x成分・y成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	this->x /= safeX; //安全な値で除算
	this->y /= safeY;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator%=(const Vector3& arg) {
	Vector2 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	this->x = ret.x;
	this->y = ret.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator=(const Vector3& arg) {
	this->x = arg.x;
	this->y = arg.y;
	return *this; //戻り値として自身の参照を返す
}


//★Vector2とVector4
Vector2 Vector2::operator+(const Vector4& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x + arg.r; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg.g;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator-(const Vector4& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x - arg.r; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg.g;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator*(const Vector4& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	ret.x = this->x * arg.r; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg.g;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator/(const Vector4& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	//r成分・g成分、それぞれ個別に0除算ガードを通す(Vector4側のb, aは使わない)
	float safeR = VectorMath::Detail::SafeDivisor(arg.r);
	float safeG = VectorMath::Detail::SafeDivisor(arg.g);
	ret.x = this->x / safeR; //安全な値で除算
	ret.y = this->y / safeG;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2 Vector2::operator%(const Vector4& arg) const {
	Vector2 ret; //計算用一時オブジェクト
	//r成分・g成分、それぞれintにキャストしてから0除算ガードを通す
	int safeR = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.r));
	int safeG = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.g));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeR); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeG);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector2& Vector2::operator+=(const Vector4& arg) {
	this->x += arg.r; //自分自身の成分と引数の成分を加算
	this->y += arg.g;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator-=(const Vector4& arg) {
	this->x -= arg.r; //自分自身の成分と引数の成分を加算
	this->y -= arg.g;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator*=(const Vector4& arg) {
	this->x *= arg.r; //自分自身の成分と引数の成分を加算
	this->y *= arg.g;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator/=(const Vector4& arg) {
	//r成分・g成分、それぞれ個別に0除算ガードを通す
	float safeR = VectorMath::Detail::SafeDivisor(arg.r);
	float safeG = VectorMath::Detail::SafeDivisor(arg.g);
	this->x /= safeR; //安全な値で除算
	this->y /= safeG;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator%=(const Vector4& arg) {
	Vector2 ret; //計算用一時オブジェクト
	//r成分・g成分、それぞれintにキャストしてから0除算ガードを通す
	int safeR = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.r));
	int safeG = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.g));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeR); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeG);
	this->x = ret.x;
	this->y = ret.y;
	return *this; //戻り値として自身の参照を返す
}

Vector2& Vector2::operator=(const Vector4& arg) {
	this->x = arg.r;
	this->y = arg.g;
	return *this; //戻り値として自身の参照を返す
}


//☆Vector3
//★Vector3とVector2
Vector3 Vector3::operator+(const Vector2& arg) const {
	Vector3 ret = *this; //計算用一時オブジェクト
	ret.x = this->x + arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator-(const Vector2& arg) const {
	Vector3 ret = *this; //計算用一時オブジェクト
	ret.x = this->x - arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator*(const Vector2& arg) const {
	Vector3 ret = *this; //計算用一時オブジェクト
	ret.x = this->x * arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator/(const Vector2& arg) const {
	Vector3 ret = *this; //計算用一時オブジェクト
	//x成分・y成分、それぞれ個別に0除算ガードを通す(z成分はVector2にないため変化しない)
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	ret.x = this->x / safeX; //安全な値で除算
	ret.y = this->y / safeY;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator%(const Vector2& arg) const {
	Vector3 ret = *this; //計算用一時オブジェクト
	//x成分・y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3& Vector3::operator+=(const Vector2& arg) {
	this->x += arg.x; //自分自身の成分と引数の成分を加算
	this->y += arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator-=(const Vector2& arg) {
	this->x -= arg.x; //自分自身の成分と引数の成分を加算
	this->y -= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator*=(const Vector2& arg) {
	this->x *= arg.x; //自分自身の成分と引数の成分を加算
	this->y *= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator/=(const Vector2& arg) {
	//x成分・y成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	this->x /= safeX; //安全な値で除算
	this->y /= safeY;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator%=(const Vector2& arg) {
	Vector3 ret; //計算用一時オブジェクト
	//x成分・y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	this->x = ret.x;
	this->y = ret.y;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator=(const Vector2& arg) {
	this->x = arg.x;
	this->y = arg.y;
	return *this; //戻り値として自身の参照を返す
}


//★Vector3とVector3
Vector3 Vector3::operator+(const Vector3& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	ret.x = this->x + arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg.y;
	ret.z = this->z + arg.z;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator-(const Vector3& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	ret.x = this->x - arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg.y;
	ret.z = this->z - arg.z;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator*(const Vector3& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	ret.x = this->x * arg.x; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg.y;
	ret.z = this->z * arg.z;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator/(const Vector3& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	//x, y, z成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	float safeZ = VectorMath::Detail::SafeDivisor(arg.z);
	ret.x = this->x / safeX; //安全な値で除算
	ret.y = this->y / safeY;
	ret.z = this->z / safeZ;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator%(const Vector3& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	//x, y, z成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	int safeZ = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.z));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	ret.z = static_cast<float>(static_cast<int>(this->z) % safeZ);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3& Vector3::operator+=(const Vector3& arg) {
	this->x += arg.x; //自分自身の成分と引数の成分を加算
	this->y += arg.y;
	this->z += arg.z;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator-=(const Vector3& arg) {
	this->x -= arg.x; //自分自身の成分と引数の成分を加算
	this->y -= arg.y;
	this->z -= arg.z;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator*=(const Vector3& arg) {
	this->x *= arg.x; //自分自身の成分と引数の成分を加算
	this->y *= arg.y;
	this->z *= arg.z;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator/=(const Vector3& arg) {
	//x, y, z成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	float safeZ = VectorMath::Detail::SafeDivisor(arg.z);
	this->x /= safeX; //安全な値で除算
	this->y /= safeY;
	this->z /= safeZ;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator%=(const Vector3& arg) {
	Vector3 ret; //計算用一時オブジェクト
	//x, y, z成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	int safeZ = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.z));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeX); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeY);
	ret.z = static_cast<float>(static_cast<int>(this->z) % safeZ);
	this->x = ret.x;
	this->y = ret.y;
	this->z = ret.z;
	return *this; //戻り値として自身の参照を返す
}

bool Vector3::operator<(const Vector3& arg) const {
	//if (this->x != arg.x) { return this->x < arg.x; }
	//if (this->y != arg.y) { return this->y < arg.y; }
	//return this->z < arg.z;
	return ((this->x < arg.x) && (this->y < arg.y) && (this->z < arg.z));
}

bool Vector3::operator>(const Vector3& arg) const {
	//return arg < *this;
	return ((this->x > arg.x) && (this->y > arg.y) && (this->z > arg.z));
}

bool Vector3::operator<=(const Vector3& arg) const {
	//return !(arg < *this);
	return ((this->x <= arg.x) && (this->y <= arg.y) && (this->z <= arg.z));
}

bool Vector3::operator>=(const Vector3& arg) const {
	//return arg <= *this;
	return ((this->x >= arg.x) && (this->y >= arg.y) && (this->z >= arg.z));
}

bool Vector3::operator==(const Vector3& arg) const {
	//return *this <= arg && arg >= *this;
	return ((this->x == arg.x) && (this->y == arg.y) && (this->z == arg.z));
}

bool Vector3::operator!=(const Vector3& arg) const {
	//return !(*this == arg);
	return ((this->x != arg.x) && (this->y != arg.y) && (this->z != arg.z));
}


//★Vector3とVector4
Vector3 Vector3::operator+(const Vector4& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	ret.x = this->x + arg.r; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg.g;
	ret.z = this->z + arg.b;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator-(const Vector4& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	ret.x = this->x - arg.r; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg.g;
	ret.z = this->z - arg.b;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator*(const Vector4& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	ret.x = this->x * arg.r; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg.g;
	ret.z = this->z * arg.b;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator/(const Vector4& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	//r, g, b成分、それぞれ個別に0除算ガードを通す(Vector4側のaは使わない)
	float safeR = VectorMath::Detail::SafeDivisor(arg.r);
	float safeG = VectorMath::Detail::SafeDivisor(arg.g);
	float safeB = VectorMath::Detail::SafeDivisor(arg.b);
	ret.x = this->x / safeR; //安全な値で除算
	ret.y = this->y / safeG;
	ret.z = this->z / safeB;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3 Vector3::operator%(const Vector4& arg) const {
	Vector3 ret; //計算用一時オブジェクト
	//r, g, b成分、それぞれintにキャストしてから0除算ガードを通す
	int safeR = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.r));
	int safeG = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.g));
	int safeB = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.b));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeR); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeG);
	ret.z = static_cast<float>(static_cast<int>(this->z) % safeB);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector3& Vector3::operator+=(const Vector4& arg) {
	this->x += arg.r; //自分自身の成分と引数の成分を加算
	this->y += arg.g;
	this->z += arg.b;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator-=(const Vector4& arg) {
	this->x -= arg.r; //自分自身の成分と引数の成分を加算
	this->y -= arg.g;
	this->z -= arg.b;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator*=(const Vector4& arg) {
	this->x *= arg.r; //自分自身の成分と引数の成分を加算
	this->y *= arg.g;
	this->z *= arg.b;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator/=(const Vector4& arg) {
	//r, g, b成分、それぞれ個別に0除算ガードを通す
	float safeR = VectorMath::Detail::SafeDivisor(arg.r);
	float safeG = VectorMath::Detail::SafeDivisor(arg.g);
	float safeB = VectorMath::Detail::SafeDivisor(arg.b);
	this->x /= safeR; //安全な値で除算
	this->y /= safeG;
	this->z /= safeB;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator%=(const Vector4& arg) {
	Vector3 ret; //計算用一時オブジェクト
	//r, g, b成分、それぞれintにキャストしてから0除算ガードを通す
	int safeR = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.r));
	int safeG = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.g));
	int safeB = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.b));
	ret.x = static_cast<float>(static_cast<int>(this->x) % safeR); //安全な値で剰余計算
	ret.y = static_cast<float>(static_cast<int>(this->y) % safeG);
	ret.z = static_cast<float>(static_cast<int>(this->z) % safeB);
	this->x = ret.x;
	this->y = ret.y;
	this->z = ret.z;
	return *this; //戻り値として自身の参照を返す
}

Vector3& Vector3::operator=(const Vector4& arg) {
	this->x = arg.r;
	this->y = arg.g;
	this->z = arg.b;
	return *this; //戻り値として自身の参照を返す
}


//☆Vector4
//★Vector4とVector2
Vector4 Vector4::operator+(const Vector2& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	ret.r = this->r + arg.x; //自分自身の成分と引数の成分を加算
	ret.g = this->g + arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator-(const Vector2& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	ret.r = this->r - arg.x; //自分自身の成分と引数の成分を加算
	ret.g = this->g - arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator*(const Vector2& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	ret.r = this->r * arg.x; //自分自身の成分と引数の成分を加算
	ret.g = this->g * arg.y;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator/(const Vector2& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	//x, y成分、それぞれ個別に0除算ガードを通す(b, aはVector2にないため変化しない)
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	ret.r = this->r / safeX; //安全な値で除算
	ret.g = this->g / safeY;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator%(const Vector2& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	//x, y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.r = static_cast<float>(static_cast<int>(this->r) % safeX); //安全な値で剰余計算
	ret.g = static_cast<float>(static_cast<int>(this->g) % safeY);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4& Vector4::operator+=(const Vector2& arg) {
	this->r += arg.x; //自分自身の成分と引数の成分を加算
	this->g += arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator-=(const Vector2& arg) {
	this->r -= arg.x; //自分自身の成分と引数の成分を加算
	this->g -= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator*=(const Vector2& arg) {
	this->r *= arg.x; //自分自身の成分と引数の成分を加算
	this->g *= arg.y;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator/=(const Vector2& arg) {
	//x, y成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	this->r /= safeX; //安全な値で除算
	this->g /= safeY;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator%=(const Vector2& arg) {
	Vector4 ret; //計算用一時オブジェクト
	//x, y成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	ret.r = static_cast<float>(static_cast<int>(this->r) % safeX); //安全な値で剰余計算
	ret.g = static_cast<float>(static_cast<int>(this->g) % safeY);
	this->r = ret.r;
	this->g = ret.g;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator=(const Vector2& arg) {
	this->r = arg.x;
	this->g = arg.y;
	return *this; //戻り値として自身の参照を返す
}


//★Vector4とVector3
Vector4 Vector4::operator+(const Vector3& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	ret.r = this->r + arg.x; //自分自身の成分と引数の成分を加算
	ret.g = this->g + arg.y;
	ret.b = this->b + arg.z;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator-(const Vector3& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	ret.r = this->r - arg.x; //自分自身の成分と引数の成分を加算
	ret.g = this->g - arg.y;
	ret.b = this->b - arg.z;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator*(const Vector3& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	ret.r = this->r * arg.x; //自分自身の成分と引数の成分を加算
	ret.g = this->g * arg.y;
	ret.b = this->b * arg.z;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator/(const Vector3& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	//x, y, z成分、それぞれ個別に0除算ガードを通す(aはVector3にないため変化しない)
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	float safeZ = VectorMath::Detail::SafeDivisor(arg.z);
	ret.r = this->r / safeX; //安全な値で除算
	ret.g = this->g / safeY;
	ret.b = this->b / safeZ;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator%(const Vector3& arg) const {
	Vector4 ret = *this; //計算用一時オブジェクト
	//x, y, z成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	int safeZ = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.z));
	ret.r = static_cast<float>(static_cast<int>(this->r) % safeX); //安全な値で剰余計算
	ret.g = static_cast<float>(static_cast<int>(this->g) % safeY);
	ret.b = static_cast<float>(static_cast<int>(this->b) % safeZ);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4& Vector4::operator+=(const Vector3& arg) {
	this->r += arg.x; //自分自身の成分と引数の成分を加算
	this->g += arg.y;
	this->b += arg.z;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator-=(const Vector3& arg) {
	this->r -= arg.x; //自分自身の成分と引数の成分を加算
	this->g -= arg.y;
	this->b -= arg.z;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator*=(const Vector3& arg) {
	this->r *= arg.x; //自分自身の成分と引数の成分を加算
	this->g *= arg.y;
	this->b *= arg.z;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator/=(const Vector3& arg) {
	//x, y, z成分、それぞれ個別に0除算ガードを通す
	float safeX = VectorMath::Detail::SafeDivisor(arg.x);
	float safeY = VectorMath::Detail::SafeDivisor(arg.y);
	float safeZ = VectorMath::Detail::SafeDivisor(arg.z);
	this->r /= safeX; //安全な値で除算
	this->g /= safeY;
	this->b /= safeZ;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator%=(const Vector3& arg) {
	Vector4 ret; //計算用一時オブジェクト
	//x, y, z成分、それぞれintにキャストしてから0除算ガードを通す
	int safeX = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.x));
	int safeY = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.y));
	int safeZ = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.z));
	ret.r = static_cast<float>(static_cast<int>(this->r) % safeX); //安全な値で剰余計算
	ret.g = static_cast<float>(static_cast<int>(this->g) % safeY);
	ret.b = static_cast<float>(static_cast<int>(this->b) % safeZ);
	this->r = ret.r;
	this->g = ret.g;
	this->b = ret.b;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator=(const Vector3& arg) {
	this->r = arg.x;
	this->g = arg.y;
	this->b = arg.z;
	return *this; //戻り値として自身の参照を返す
}


//★Vector4とVector4
Vector4 Vector4::operator+(const Vector4& arg) const {
	Vector4 ret; //計算用一時オブジェクト
	ret.r = this->r + arg.a; //自分自身の成分と引数の成分を加算
	ret.g = this->g + arg.g;
	ret.b = this->b + arg.b;
	ret.a = this->a + arg.a;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator-(const Vector4& arg) const {
	Vector4 ret; //計算用一時オブジェクト
	ret.r = this->r - arg.r; //自分自身の成分と引数の成分を加算
	ret.g = this->g - arg.g;
	ret.b = this->b - arg.b;
	ret.a = this->a - arg.a;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator*(const Vector4& arg) const {
	Vector4 ret; //計算用一時オブジェクト
	ret.r = this->r * arg.r; //自分自身の成分と引数の成分を加算
	ret.g = this->g * arg.g;
	ret.b = this->b * arg.b;
	ret.a = this->a * arg.a;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator/(const Vector4& arg) const {
	Vector4 ret; //計算用一時オブジェクト
	//r, g, b, a成分、それぞれ個別に0除算ガードを通す
	float safeR = VectorMath::Detail::SafeDivisor(arg.r);
	float safeG = VectorMath::Detail::SafeDivisor(arg.g);
	float safeB = VectorMath::Detail::SafeDivisor(arg.b);
	float safeA = VectorMath::Detail::SafeDivisor(arg.a);
	ret.r = this->r / safeR; //安全な値で除算
	ret.g = this->g / safeG;
	ret.b = this->b / safeB;
	ret.a = this->a / safeA;
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4 Vector4::operator%(const Vector4& arg) const {
	Vector4 ret; //計算用一時オブジェクト
	//r, g, b, a成分、それぞれintにキャストしてから0除算ガードを通す
	int safeR = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.r));
	int safeG = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.g));
	int safeB = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.b));
	int safeA = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.a));
	ret.r = static_cast<float>(static_cast<int>(this->r) % safeR); //安全な値で剰余計算
	ret.g = static_cast<float>(static_cast<int>(this->g) % safeG);
	ret.b = static_cast<float>(static_cast<int>(this->b) % safeB);
	ret.a = static_cast<float>(static_cast<int>(this->a) % safeA);
	return ret; //戻り値として一時オブジェクトを返す
}

Vector4& Vector4::operator+=(const Vector4& arg) {
	this->r += arg.r; //自分自身の成分と引数の成分を加算
	this->g += arg.g;
	this->b += arg.b;
	this->a += arg.a;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator-=(const Vector4& arg) {
	this->r -= arg.r; //自分自身の成分と引数の成分を加算
	this->g -= arg.g;
	this->b -= arg.b;
	this->a -= arg.a;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator*=(const Vector4& arg) {
	this->r *= arg.r; //自分自身の成分と引数の成分を加算
	this->g *= arg.g;
	this->b *= arg.b;
	this->a *= arg.a;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator/=(const Vector4& arg) {
	//r, g, b, a成分、それぞれ個別に0除算ガードを通す
	float safeR = VectorMath::Detail::SafeDivisor(arg.r);
	float safeG = VectorMath::Detail::SafeDivisor(arg.g);
	float safeB = VectorMath::Detail::SafeDivisor(arg.b);
	float safeA = VectorMath::Detail::SafeDivisor(arg.a);
	this->r /= safeR; //安全な値で除算
	this->g /= safeG;
	this->b /= safeB;
	this->a /= safeA;
	return *this; //戻り値として自身の参照を返す
}

Vector4& Vector4::operator%=(const Vector4& arg) {
	Vector4 ret; //計算用一時オブジェクト
	//r, g, b, a成分、それぞれintにキャストしてから0除算ガードを通す
	int safeR = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.r));
	int safeG = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.g));
	int safeB = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.b));
	int safeA = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg.a));
	ret.r = static_cast<float>(static_cast<int>(this->r) % safeR); //安全な値で剰余計算
	ret.g = static_cast<float>(static_cast<int>(this->g) % safeG);
	ret.b = static_cast<float>(static_cast<int>(this->b) % safeB);
	ret.a = static_cast<float>(static_cast<int>(this->a) % safeA);
	this->r = ret.r;
	this->g = ret.g;
	this->b = ret.b;
	this->a = ret.a;
	return *this; //戻り値として自身の参照を返す
}

bool Vector4::operator<(const Vector4& arg) const {
	//if (this->r != arg.r) { return this->r < arg.r; }
	//if (this->g != arg.g) { return this->g < arg.g; }
	//if (this->b != arg.b) { return this->b < arg.b; }
	//return this->a < arg.a;
	return ((this->r < arg.r) && (this->g < arg.g) && (this->b < arg.b) && (this->a < arg.a));
}

bool Vector4::operator>(const Vector4& arg) const {
	//return arg < *this;
	return ((this->r > arg.r) && (this->g > arg.g) && (this->b > arg.b) && (this->a > arg.a));
}

bool Vector4::operator<=(const Vector4& arg) const {
	//return !(arg < *this);
	return ((this->r <= arg.r) && (this->g <= arg.g) && (this->b <= arg.b) && (this->a <= arg.a));
}

bool Vector4::operator>=(const Vector4& arg) const {
	//return arg <= *this;
	return ((this->r >= arg.r) && (this->g >= arg.g) && (this->b >= arg.b) && (this->a >= arg.a));
}

bool Vector4::operator==(const Vector4& arg) const {
	//return *this <= arg && arg >= *this;
	return ((this->r == arg.r) && (this->g == arg.g) && (this->b == arg.b) && (this->a == arg.a));
}

bool Vector4::operator!=(const Vector4& arg) const {
	//return !(*this == arg);
	return ((this->r != arg.r) && (this->g != arg.g) && (this->b != arg.b) && (this->a != arg.a));
}


//☆Vector4_ColorCode
bool Vector4_ColorCode::operator<(const Vector4_ColorCode& arg) const {
	//if (this->red != arg.red) { return this->red < arg.red; }
	//if (this->green != arg.green) { return this->green < arg.green; }
	//if (this->blue != arg.blue) { return this->blue < arg.blue; }
	//return this->alpha < arg.alpha;
	return ((this->red < arg.red) && (this->green < arg.green) && (this->blue < arg.blue) && (this->alpha < arg.alpha));
}

bool Vector4_ColorCode::operator>(const Vector4_ColorCode& arg) const {
	//return arg < *this;
	return ((this->red > arg.red) && (this->green > arg.green) && (this->blue > arg.blue) && (this->alpha > arg.alpha));
}

bool Vector4_ColorCode::operator<=(const Vector4_ColorCode& arg) const {
	//return !(arg < *this);
	return ((this->red <= arg.red) && (this->green <= arg.green) && (this->blue <= arg.blue) && (this->alpha <= arg.alpha));
}

bool Vector4_ColorCode::operator>=(const Vector4_ColorCode& arg) const {
	//return arg <= *this;
	return ((this->red >= arg.red) && (this->green >= arg.green) && (this->blue >= arg.blue) && (this->alpha >= arg.alpha));
}

bool Vector4_ColorCode::operator==(const Vector4_ColorCode& arg) const {
	//return *this <= arg && arg >= *this;
	return ((this->red == arg.red) && (this->green == arg.green) && (this->blue == arg.blue) && (this->alpha == arg.alpha));
}

bool Vector4_ColorCode::operator!=(const Vector4_ColorCode& arg) const {
	//return !(*this == arg);
	return ((this->red != arg.red) && (this->green != arg.green) && (this->blue != arg.blue) && (this->alpha != arg.alpha));
}

//sqrt（平方根計算）、fabs（絶対値）を使うために必要
#include <cmath>
//assert（デバッグ時のみ有効な検証用マクロ）を使うために必要
#include <cassert>

//===== VectorMath::Detail（内部実装用） =====

float VectorMath::Detail::SafeDivisor(float divisor) {
	//絶対値がVECTOR_EPSILON以下なら「ほぼ0」とみなす
	if (std::fabs(divisor) <= VECTOR_EPSILON) {
		//デバッグビルドの時だけ、ここで実行が止まって気づけるようにする
		//（Releaseビルドではassertは無効化されるため、下のreturnがそのまま使われる）
		assert(false && "0除算(または0に極めて近い値での除算)を検知しました。安全な値(1.0f)にフォールバックします。");
		//安全な代替値を返す
		return 1.0f;
	}
	//0に近くなければ、そのまま元の値を返す
	return divisor;
}

int VectorMath::Detail::SafeDivisorInt(int divisor) {
	//intなので、0かどうかは直接比較で判定できる
	if (divisor == 0) {
		//デバッグビルドの時だけ、ここで実行が止まって気づけるようにする
		assert(false && "0除算(整数)を検知しました。安全な値(1)にフォールバックします。");
		//安全な代替値を返す
		return 1;
	}
	//0でなければ、そのまま元の値を返す
	return divisor;
}

//===== VectorMath：Vector2用 =====

float VectorMath::Dot(Vector2 a, Vector2 b) {
	//各成分同士を掛けて、足し合わせる
	return (a.x * b.x) + (a.y * b.y);
}

float VectorMath::LengthSq(Vector2 v) {
	//自分自身との内積が「長さの2乗」と等しくなる、という数学的性質を利用
	return Dot(v, v);
}

float VectorMath::Length(Vector2 v) {
	//長さの2乗の平方根を取ることで、実際の長さになる
	return std::sqrt(LengthSq(v));
}

Vector2 VectorMath::Normalized(Vector2 v) {
	//長さを求める
	float len = Length(v);
	//長さがほぼ0の場合は、0除算を避けるためそのまま返す（ゼロベクトルはそのままゼロベクトル）
	if (len <= VECTOR_EPSILON) {
		return v;
	}
	//各成分を長さで割ることで、長さ1のベクトルにする
	return Vector2{ v.x / len, v.y / len };
}

void VectorMath::Normalize(Vector2& v) {
	//Normalizedの結果を、引数自体に代入して書き換える
	v = Normalized(v);
}

//===== VectorMath：Vector3用 =====

float VectorMath::Dot(Vector3 a, Vector3 b) {
	//各成分同士を掛けて、足し合わせる
	return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}

Vector3 VectorMath::Cross(Vector3 a, Vector3 b) {
	//外積の公式通りに各成分を計算する
	Vector3 ret;
	ret.x = (a.y * b.z) - (a.z * b.y);
	ret.y = (a.z * b.x) - (a.x * b.z);
	ret.z = (a.x * b.y) - (a.y * b.x);
	return ret;
}

float VectorMath::LengthSq(Vector3 v) {
	//自分自身との内積が「長さの2乗」と等しくなる
	return Dot(v, v);
}

float VectorMath::Length(Vector3 v) {
	//長さの2乗の平方根を取ることで、実際の長さになる
	return std::sqrt(LengthSq(v));
}

Vector3 VectorMath::Normalized(Vector3 v) {
	//長さを求める
	float len = Length(v);
	//長さがほぼ0の場合は、0除算を避けるためそのまま返す
	if (len <= VECTOR_EPSILON) {
		return v;
	}
	//各成分を長さで割ることで、長さ1のベクトルにする
	return Vector3{ v.x / len, v.y / len, v.z / len };
}

void VectorMath::Normalize(Vector3& v) {
	//Normalizedの結果を、引数自体に代入して書き換える
	v = Normalized(v);
}

//===== VectorMath：Vector4用 =====

float VectorMath::Dot(Vector4 a, Vector4 b) {
	//r, g, b, aの4成分すべてを使って計算する
	return (a.r * b.r) + (a.g * b.g) + (a.b * b.b) + (a.a * b.a);
}

float VectorMath::LengthSq(Vector4 v) {
	//自分自身との内積が「長さの2乗」と等しくなる
	return Dot(v, v);
}

float VectorMath::Length(Vector4 v) {
	//長さの2乗の平方根を取ることで、実際の長さになる
	return std::sqrt(LengthSq(v));
}

Vector4 VectorMath::Normalized(Vector4 v) {
	//長さを求める
	float len = Length(v);
	//長さがほぼ0の場合は、0除算を避けるためそのまま返す
	if (len <= VECTOR_EPSILON) {
		return v;
	}
	//各成分を長さで割ることで、長さ1のベクトルにする
	return Vector4{ v.r / len, v.g / len, v.b / len, v.a / len };
}

void VectorMath::Normalize(Vector4& v) {
	//Normalizedの結果を、引数自体に代入して書き換える
	v = Normalized(v);
}