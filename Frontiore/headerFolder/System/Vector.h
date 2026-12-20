#pragma once
#include <cstdint>
#include <vector>
#include <concepts>

//Vectorの構造体を先んじて作っておくためのファイル
//というか、「RootGameData.h」と「Character.h」で万が一にも循環参照にならないようにするための場所
//x多分、「Vector」自体は「ある」んだろうけど、なんか見つけるの面倒で
//面倒だったのはそうなんだけど、望んでた機能が無いから新しく作ったもの

//0除算やベクター計算についても対応済み


//ゼロ除算判定に使う許容誤差（この値以下は「ほぼ0」とみなす）
constexpr float VECTOR_EPSILON = 0.0001f;//concept（コンセプト）を使うために必要

//テンプレートの型Tを「数値型のみ」に制限するための独自コンセプト
//後から範囲を変えたくなった場合は、この定義部分だけ直せば
//Numericを使っている全部のテンプレート関数に一括で反映される
template<typename T>
concept Numeric = std::integral<T> || std::floating_point<T>;

//ここで前方宣言をしておかなければエラーになる
//ちなみに、Vector2に関しては必要はないが、一個だけ無いのもモヤモヤするので、書いておく。
struct Vector2;
struct Vector3;
struct Vector4;

//・中央が原点なものと、配列基準で左上が原点なものの変換コード

//中央を左上に
Vector2 CenterToUpleft(Vector2 Center);
//左上を中央に
Vector2 UpleftToCenter(Vector2 UpperLeft);

//比較演算子のオーバーロードに関してだが、「x,y,z,r,g,b,a」のそれぞれを個別で比較したうえで、全ての判定が通る場合のみtrueの判定になるので、そこだけは注意！！
//あ、colorやvector4はalphaの判定も入るので注意
//最悪cppファイルを読め

struct Vector2 {
	float x;
	float y;
	//Vector2同士(代入演算子は作らない)
	Vector2 operator+(const Vector2&) const;
	Vector2 operator-(const Vector2&) const;
	Vector2 operator*(const Vector2&) const;
	Vector2 operator/(const Vector2&) const;
	Vector2 operator%(const Vector2&) const;

	Vector2& operator+=(const Vector2&);
	Vector2& operator-=(const Vector2&);
	Vector2& operator*=(const Vector2&);
	Vector2& operator/=(const Vector2&);
	Vector2& operator%=(const Vector2&);

	bool operator<(const Vector2&) const;
	bool operator>(const Vector2&) const;
	bool operator<=(const Vector2&) const;
	bool operator>=(const Vector2&) const;
	bool operator==(const Vector2&) const;
	bool operator!=(const Vector2&) const;

	//Vector3と(ただし比較演算子は行わない)
	Vector2 operator+(const Vector3&) const;
	Vector2 operator-(const Vector3&) const;
	Vector2 operator*(const Vector3&) const;
	Vector2 operator/(const Vector3&) const;
	Vector2 operator%(const Vector3&) const;

	Vector2& operator+=(const Vector3&);
	Vector2& operator-=(const Vector3&);
	Vector2& operator*=(const Vector3&);
	Vector2& operator/=(const Vector3&);
	Vector2& operator%=(const Vector3&);

	Vector2& operator=(const Vector3&);

	//Vector4と(ただし比較演算子は行わない)
	Vector2 operator+(const Vector4&) const;
	Vector2 operator-(const Vector4&) const;
	Vector2 operator*(const Vector4&) const;
	Vector2 operator/(const Vector4&) const;
	Vector2 operator%(const Vector4&) const;

	Vector2& operator+=(const Vector4&);
	Vector2& operator-=(const Vector4&);
	Vector2& operator*=(const Vector4&);
	Vector2& operator/=(const Vector4&);
	Vector2& operator%=(const Vector4&);

	Vector2& operator=(const Vector4&);

	//型関係なく、数値型のみと(ただし比較演算子は行わない)
	//Numericコンセプトにより、int/float/double等の数値型以外が渡されるとコンパイル時にわかりやすいエラーが出る
	template<Numeric T>
	inline Vector2 operator+(const T& arg) const;
	template<Numeric T>
	inline Vector2 operator-(const T& arg) const;
	template<Numeric T>
	inline Vector2 operator*(const T& arg) const;
	template<Numeric T>
	inline Vector2 operator/(const T& arg) const;
	template<Numeric T>
	inline Vector2 operator%(const T& arg) const;

	template<Numeric T>
	inline Vector2& operator+=(const T& arg);
	template<Numeric T>
	inline Vector2& operator-=(const T& arg);
	template<Numeric T>
	inline Vector2& operator*=(const T& arg);
	template<Numeric T>
	inline Vector2& operator/=(const T& arg);
	template<Numeric T>
	inline Vector2& operator%=(const T& arg);

	template<Numeric T>
	inline Vector2& operator=(const T& arg);
};

struct Vector3 {
	float x;
	float y;
	float z;

	//Vector2と(ただし比較演算子は行わない)
	Vector3 operator+(const Vector2&) const;
	Vector3 operator-(const Vector2&) const;
	Vector3 operator*(const Vector2&) const;
	Vector3 operator/(const Vector2&) const;
	Vector3 operator%(const Vector2&) const;

	Vector3& operator+=(const Vector2&);
	Vector3& operator-=(const Vector2&);
	Vector3& operator*=(const Vector2&);
	Vector3& operator/=(const Vector2&);
	Vector3& operator%=(const Vector2&);

	Vector3& operator=(const Vector2&);

	//Vector3同士(代入演算子は作らない)
	Vector3 operator+(const Vector3&) const;
	Vector3 operator-(const Vector3&) const;
	Vector3 operator*(const Vector3&) const;
	Vector3 operator/(const Vector3&) const;
	Vector3 operator%(const Vector3&) const;

	Vector3& operator+=(const Vector3&);
	Vector3& operator-=(const Vector3&);
	Vector3& operator*=(const Vector3&);
	Vector3& operator/=(const Vector3&);
	Vector3& operator%=(const Vector3&);

	bool operator<(const Vector3&) const;
	bool operator>(const Vector3&) const;
	bool operator<=(const Vector3&) const;
	bool operator>=(const Vector3&) const;
	bool operator==(const Vector3&) const;
	bool operator!=(const Vector3&) const;

	//Vector4と(ただし比較演算子は行わない)
	Vector3 operator+(const Vector4&) const;
	Vector3 operator-(const Vector4&) const;
	Vector3 operator*(const Vector4&) const;
	Vector3 operator/(const Vector4&) const;
	Vector3 operator%(const Vector4&) const;

	Vector3& operator+=(const Vector4&);
	Vector3& operator-=(const Vector4&);
	Vector3& operator*=(const Vector4&);
	Vector3& operator/=(const Vector4&);
	Vector3& operator%=(const Vector4&);

	Vector3& operator=(const Vector4&);

	//型関係なく、変数一個と(ただし比較演算子は行わない)
	template<Numeric T>
	inline Vector3 operator+(const T& arg) const;
	template<Numeric T>
	inline Vector3 operator-(const T& arg) const;
	template<Numeric T>
	inline Vector3 operator*(const T& arg) const;
	template<Numeric T>
	inline Vector3 operator/(const T& arg) const;
	template<Numeric T>
	inline Vector3 operator%(const T& arg) const;

	template<Numeric T>
	inline Vector3& operator+=(const T& arg);
	template<Numeric T>
	inline Vector3& operator-=(const T& arg);
	template<Numeric T>
	inline Vector3& operator*=(const T& arg);
	template<Numeric T>
	inline Vector3& operator/=(const T& arg);
	template<Numeric T>
	inline Vector3& operator%=(const T& arg);

	template<Numeric T>
	inline Vector3& operator=(const T& arg);
};

struct Vector4 {
	float r;
	float g;
	float b;
	float a;

	//Vector2と(ただし比較演算子は行わない)
	Vector4 operator+(const Vector2&) const;
	Vector4 operator-(const Vector2&) const;
	Vector4 operator*(const Vector2&) const;
	Vector4 operator/(const Vector2&) const;
	Vector4 operator%(const Vector2&) const;

	Vector4& operator+=(const Vector2&);
	Vector4& operator-=(const Vector2&);
	Vector4& operator*=(const Vector2&);
	Vector4& operator/=(const Vector2&);
	Vector4& operator%=(const Vector2&);

	Vector4& operator=(const Vector2&);

	//Vector3同士(代入演算子は作らない)
	Vector4 operator+(const Vector3&) const;
	Vector4 operator-(const Vector3&) const;
	Vector4 operator*(const Vector3&) const;
	Vector4 operator/(const Vector3&) const;
	Vector4 operator%(const Vector3&) const;

	Vector4& operator+=(const Vector3&);
	Vector4& operator-=(const Vector3&);
	Vector4& operator*=(const Vector3&);
	Vector4& operator/=(const Vector3&);
	Vector4& operator%=(const Vector3&);

	Vector4& operator=(const Vector3&);

	//Vector4と(ただし比較演算子は行わない)
	Vector4 operator+(const Vector4&) const;
	Vector4 operator-(const Vector4&) const;
	Vector4 operator*(const Vector4&) const;
	Vector4 operator/(const Vector4&) const;
	Vector4 operator%(const Vector4&) const;

	Vector4& operator+=(const Vector4&);
	Vector4& operator-=(const Vector4&);
	Vector4& operator*=(const Vector4&);
	Vector4& operator/=(const Vector4&);
	Vector4& operator%=(const Vector4&);

	bool operator<(const Vector4&) const;
	bool operator>(const Vector4&) const;
	bool operator<=(const Vector4&) const;
	bool operator>=(const Vector4&) const;
	bool operator==(const Vector4&) const;
	bool operator!=(const Vector4&) const;

	//型関係なく、変数一個と(ただし比較演算子は行わない)
	template<Numeric T>
	inline Vector4 operator+(const T& arg) const;
	template<Numeric T>
	inline Vector4 operator-(const T& arg) const;
	template<Numeric T>
	inline Vector4 operator*(const T& arg) const;
	template<Numeric T>
	inline Vector4 operator/(const T& arg) const;
	template<Numeric T>
	inline Vector4 operator%(const T& arg) const;

	template<Numeric T>
	inline Vector4& operator+=(const T& arg);
	template<Numeric T>
	inline Vector4& operator-=(const T& arg);
	template<Numeric T>
	inline Vector4& operator*=(const T& arg);
	template<Numeric T>
	inline Vector4& operator/=(const T& arg);
	template<Numeric T>
	inline Vector4& operator%=(const T& arg);

	template<Numeric T>
	inline Vector4& operator=(const T& arg);
};

//カラーコード（０～２５５）バージョン
struct Vector4_ColorCode {
	uint8_t red;
	uint8_t green;
	uint8_t blue;
	uint8_t alpha;

	//代入演算子はともかく、比較演算子は作っておく
	bool operator<(const Vector4_ColorCode&) const;
	bool operator>(const Vector4_ColorCode&) const;
	bool operator<=(const Vector4_ColorCode&) const;
	bool operator>=(const Vector4_ColorCode&) const;
	bool operator==(const Vector4_ColorCode&) const;
	bool operator!=(const Vector4_ColorCode&) const;
};

//画像の左上と右下（あるいは左下と右上）を取得するときによく使うからここでやっておく
//結構使うし、マウス位置関係でも使える
struct objPos {
	Vector2 start;
	Vector2 end;
};


//ベクトルの数学的な計算をまとめる名前空間
//（構造体Vector2/3/4自体はこの中には入れず、既存コードへの影響をゼロにする）
namespace VectorMath {

	//内部実装用の名前空間
	//「一応呼べるが、直接使わないでほしい」という意思表示のためのもの
	//テンプレート版演算子(Vector.h内)からも参照できるよう、あえて公開関数にしてある
	namespace Detail {

		//float用の0除算ガード
		//「割る数」を受け取り、0に近すぎる場合は安全な代替値(1.0f)を返す
		float SafeDivisor(float divisor);

		//int用の0除算ガード(operator%系で、static_castした後の値を渡す想定)
		//「割る数(int化済み)」を受け取り、0の場合は安全な代替値(1)を返す
		int SafeDivisorInt(int divisor);

	} //namespace Detail

	//===== Vector2用 =====
	//内積（2つのベクトルの向きの近さを表すスカラー値）
	float Dot(Vector2 a, Vector2 b);
	//長さの2乗（平方根を省くぶん高速。大小比較だけならこちらで十分）
	float LengthSq(Vector2 v);
	//長さ（内部でLengthSqの結果をsqrtする）
	float Length(Vector2 v);
	//正規化した新しいベクトルを返す（元のvは変更しない）
	Vector2 Normalized(Vector2 v);
	//引数のベクトル自体を正規化して書き換える（参照渡し）
	void Normalize(Vector2& v);

	//===== Vector3用 =====
	//内積
	float Dot(Vector3 a, Vector3 b);
	//外積（3次元でのみ意味を持つ計算。2つのベクトルに垂直な新しいベクトルを返す）
	Vector3 Cross(Vector3 a, Vector3 b);
	//長さの2乗
	float LengthSq(Vector3 v);
	//長さ
	float Length(Vector3 v);
	//正規化した新しいベクトルを返す
	Vector3 Normalized(Vector3 v);
	//引数自体を正規化して書き換える
	void Normalize(Vector3& v);

	//===== Vector4用 =====
	//内積（r, g, b, aの4成分すべてを使って計算）
	float Dot(Vector4 a, Vector4 b);
	//長さの2乗
	float LengthSq(Vector4 v);
	//長さ
	float Length(Vector4 v);
	//正規化した新しいベクトルを返す
	Vector4 Normalized(Vector4 v);
	//引数自体を正規化して書き換える
	void Normalize(Vector4& v);

} //namespace VectorMath


//Floatコードを作るための変数

template<Numeric T, Numeric U>
Vector2 MakeFloat2(T x, U y) {
	float fx = static_cast<float>(x);
	float fy = static_cast<float>(y);
	return Vector2{ fx,fy };
}

template<Numeric T, Numeric U, Numeric V>
Vector3 MakeFloat3(T x, U y, V z) {
	float fx = static_cast<float>(x);
	float fy = static_cast<float>(y);
	float fz = static_cast<float>(z);
	return Vector3{ fx,fy,fz };
}

template<Numeric T, Numeric U, Numeric V, Numeric W>
Vector4 MakeFloat4(T x, U y, V z, W a) {
	float fx = static_cast<float>(x);
	float fy = static_cast<float>(y);
	float fz = static_cast<float>(z);
	float fa = static_cast<float>(a);
	return Vector4{ fx,fy,fz,fa };
}

template<Numeric T, Numeric U, Numeric V, Numeric W>
Vector4_ColorCode MakeColor4(T r, U g, V b, W a) {
	int fr = static_cast<int>(r);
	int fg = static_cast<int>(g);
	int fb = static_cast<int>(b);
	int fa = static_cast<int>(a);
	if (fr < 0) {
		fr = 0;
	}
	else if (fr >= 255) {
		fr = 255;
	}

	if (fg < 0) {
		fg = 0;
	}
	else if (fg >= 255) {
		fg = 255;
	}

	if (fb < 0) {
		fb = 0;
	}
	else if (fb >= 255) {
		fb = 255;
	}

	if (fa < 0) {
		fa = 0;
	}
	else if (fa >= 255) {
		fa = 255;
	}

	uint8_t ui8r = static_cast<uint8_t>(fr);
	uint8_t ui8g = static_cast<uint8_t>(fg);
	uint8_t ui8b = static_cast<uint8_t>(fb);
	uint8_t ui8a = static_cast<uint8_t>(fa);

	return Vector4_ColorCode{ ui8r,ui8g, ui8b, ui8a };
}


//☆Vector2
//★Vector2と単数
template<Numeric T>
inline Vector2 Vector2::operator+(const T& arg) const {
	Vector2 ret = {}; //計算用一時オブジェクト
	ret.x = this->x + arg; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector2 Vector2::operator-(const T& arg) const {
	Vector2 ret = {}; //計算用一時オブジェクト
	ret.x = this->x - arg; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector2 Vector2::operator*(const T& arg) const {
	Vector2 ret = {}; //計算用一時オブジェクト
	ret.x = this->x * arg; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector2 Vector2::operator/(const T& arg) const {
	Vector2 ret = {}; //計算用一時オブジェクト
	//割る数をfloatに変換し、0除算ガードを通す(0に近ければ1.0fに差し替わる)
	float safeArg = VectorMath::Detail::SafeDivisor(static_cast<float>(arg));
	ret.x = this->x / safeArg; //安全な値で除算
	ret.y = this->y / safeArg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector2 Vector2::operator%(const T& arg) const {
	Vector2 ret = {}; //計算用一時オブジェクト
	//割る数をintにキャストしてから、0除算ガードを通す(0であれば1に差し替わる)
	int safeArg = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg));
	ret.x = static_cast<int>(this->x) % safeArg; //安全な値で剰余計算
	ret.y = static_cast<int>(this->y) % safeArg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector2& Vector2::operator+=(const T& arg) {
	this->x += arg; //自分自身の成分と引数の成分を加算
	this->y += arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector2& Vector2::operator-=(const T& arg) {
	this->x -= arg; //自分自身の成分と引数の成分を加算
	this->y -= arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector2& Vector2::operator*=(const T& arg) {
	this->x *= arg; //自分自身の成分と引数の成分を加算
	this->y *= arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector2& Vector2::operator/=(const T& arg) {
	//割る数をfloatに変換し、0除算ガードを通す
	float safeArg = VectorMath::Detail::SafeDivisor(static_cast<float>(arg));
	this->x /= safeArg; //安全な値で除算
	this->y /= safeArg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector2& Vector2::operator%=(const T& arg) {
	Vector2 ret = {}; //計算用一時オブジェクト
	//割る数をintにキャストしてから、0除算ガードを通す
	int safeArg = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg));
	ret.x = static_cast<int>(this->x) % safeArg; //安全な値で剰余計算
	ret.y = static_cast<int>(this->y) % safeArg;
	this->x = ret.x;
	this->y = ret.y;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector2& Vector2::operator=(const T& arg) {
	this->x = arg;
	this->y = arg;
	return *this; //戻り値として自身の参照を返す
}


//☆Vector3
//★Vector3と単数
template<Numeric T>
inline Vector3 Vector3::operator+(const T& arg) const {
	Vector3 ret = {}; //計算用一時オブジェクト
	ret.x = this->x + arg; //自分自身の成分と引数の成分を加算
	ret.y = this->y + arg;
	ret.z = this->z + arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector3 Vector3::operator-(const T& arg) const {
	Vector3 ret = {}; //計算用一時オブジェクト
	ret.x = this->x - arg; //自分自身の成分と引数の成分を加算
	ret.y = this->y - arg;
	ret.z = this->z - arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector3 Vector3::operator*(const T& arg) const {
	Vector3 ret = {}; //計算用一時オブジェクト
	ret.x = this->x * arg; //自分自身の成分と引数の成分を加算
	ret.y = this->y * arg;
	ret.z = this->z * arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector3 Vector3::operator/(const T& arg) const {
	Vector3 ret = {}; //計算用一時オブジェクト
	//割る数をfloatに変換し、0除算ガードを通す(0に近ければ1.0fに差し替わる)
	float safeArg = VectorMath::Detail::SafeDivisor(static_cast<float>(arg));
	ret.x = this->x / safeArg; //安全な値で除算
	ret.y = this->y / safeArg;
	ret.z = this->z / safeArg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector3 Vector3::operator%(const T& arg) const {
	Vector3 ret = {}; //計算用一時オブジェクト
	//割る数をintにキャストしてから、0除算ガードを通す(0であれば1に差し替わる)
	int safeArg = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg));
	ret.x = static_cast<int>(this->x) % safeArg; //安全な値で剰余計算
	ret.y = static_cast<int>(this->y) % safeArg;
	ret.z = static_cast<int>(this->z) % safeArg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector3& Vector3::operator+=(const T& arg) {
	this->x += arg; //自分自身の成分と引数の成分を加算
	this->y += arg;
	this->z += arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector3& Vector3::operator-=(const T& arg) {
	this->x -= arg; //自分自身の成分と引数の成分を加算
	this->y -= arg;
	this->z -= arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector3& Vector3::operator*=(const T& arg) {
	this->x *= arg; //自分自身の成分と引数の成分を加算
	this->y *= arg;
	this->z *= arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector3& Vector3::operator/=(const T& arg) {
	//割る数をfloatに変換し、0除算ガードを通す
	float safeArg = VectorMath::Detail::SafeDivisor(static_cast<float>(arg));
	this->x /= safeArg; //安全な値で除算
	this->y /= safeArg;
	this->z /= safeArg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector3& Vector3::operator%=(const T& arg) {
	Vector3 ret = {}; //計算用一時オブジェクト
	//割る数をintにキャストしてから、0除算ガードを通す
	int safeArg = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg));
	ret.x = static_cast<int>(this->x) % safeArg; //安全な値で剰余計算
	ret.y = static_cast<int>(this->y) % safeArg;
	ret.z = static_cast<int>(this->z) % safeArg;
	this->x = ret.x;
	this->y = ret.y;
	this->z = ret.z;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector3& Vector3::operator=(const T& arg) {
	this->x = arg;
	this->y = arg;
	this->z = arg;
	return *this; //戻り値として自身の参照を返す
}


//☆Vector4
//★Vector4と単数
template<Numeric T>
inline Vector4 Vector4::operator+(const T& arg) const {
	Vector4 ret = {}; //計算用一時オブジェクト
	ret.r = this->r + arg; //自分自身の成分と引数の成分を加算
	ret.g = this->g + arg;
	ret.b = this->b + arg;
	ret.a = this->a + arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector4 Vector4::operator-(const T& arg) const {
	Vector4 ret = {}; //計算用一時オブジェクト
	ret.r = this->r - arg; //自分自身の成分と引数の成分を加算
	ret.g = this->g - arg;
	ret.b = this->b - arg;
	ret.a = this->a - arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector4 Vector4::operator*(const T& arg) const {
	Vector4 ret = {}; //計算用一時オブジェクト
	ret.r = this->r * arg; //自分自身の成分と引数の成分を加算
	ret.g = this->g * arg;
	ret.b = this->b * arg;
	ret.a = this->a * arg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector4 Vector4::operator/(const T& arg) const {
	Vector4 ret = {}; //計算用一時オブジェクト
	//割る数をfloatに変換し、0除算ガードを通す(0に近ければ1.0fに差し替わる)
	float safeArg = VectorMath::Detail::SafeDivisor(static_cast<float>(arg));
	ret.r = this->r / safeArg; //安全な値で除算
	ret.g = this->g / safeArg;
	ret.b = this->b / safeArg;
	ret.a = this->a / safeArg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector4 Vector4::operator%(const T& arg) const {
	Vector4 ret = {}; //計算用一時オブジェクト
	//割る数をintにキャストしてから、0除算ガードを通す(0であれば1に差し替わる)
	int safeArg = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg));
	ret.r = static_cast<int>(this->r) % safeArg; //安全な値で剰余計算
	ret.g = static_cast<int>(this->g) % safeArg;
	ret.b = static_cast<int>(this->b) % safeArg;
	ret.a = static_cast<int>(this->a) % safeArg;
	return ret; //戻り値として一時オブジェクトを返す
}

template<Numeric T>
inline Vector4& Vector4::operator+=(const T& arg) {
	this->r += arg; //自分自身の成分と引数の成分を加算
	this->g += arg;
	this->b += arg;
	this->a += arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector4& Vector4::operator-=(const T& arg) {
	this->r -= arg; //自分自身の成分と引数の成分を加算
	this->g -= arg;
	this->b -= arg;
	this->a -= arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector4& Vector4::operator*=(const T& arg) {
	this->r *= arg; //自分自身の成分と引数の成分を加算
	this->g *= arg;
	this->b *= arg;
	this->a *= arg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector4& Vector4::operator/=(const T& arg) {
	//割る数をfloatに変換し、0除算ガードを通す
	float safeArg = VectorMath::Detail::SafeDivisor(static_cast<float>(arg));
	this->r /= safeArg; //安全な値で除算
	this->g /= safeArg;
	this->b /= safeArg;
	this->a /= safeArg;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector4& Vector4::operator%=(const T& arg) {
	Vector4 ret = {}; //計算用一時オブジェクト
	//割る数をintにキャストしてから、0除算ガードを通す
	int safeArg = VectorMath::Detail::SafeDivisorInt(static_cast<int>(arg));
	ret.r = static_cast<int>(this->r) % safeArg; //安全な値で剰余計算
	ret.g = static_cast<int>(this->g) % safeArg;
	ret.b = static_cast<int>(this->b) % safeArg;
	ret.a = static_cast<int>(this->a) % safeArg;
	this->r = ret.r;
	this->g = ret.g;
	this->b = ret.b;
	this->a = ret.a;
	return *this; //戻り値として自身の参照を返す
}

template<Numeric T>
inline Vector4& Vector4::operator=(const T& arg) {
	this->r = arg;
	this->g = arg;
	this->b = arg;
	this->a = arg;
	return *this; //戻り値として自身の参照を返す
}