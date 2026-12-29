#pragma once

enum class CardType
{
	Attack,		// アタック
	Skill,		// スキル
	Move,		// 移動
	Power,		// パワー
    Status,		// お邪魔（状態異常カード)
    Curse,      // 呪い   (使用不可)
};

enum class RangeType
{
    None,
    Adjacent,   // 上下左右1マス
    Cross,      // 十字
    Area,       // 正方形
    Diamond,    // ひし形
    Diagonal,   // 斜め4方向
    DiagonalCross, // 十字＋斜め（全8方向）
    Line,       // 直線（貫通）
    Cone,       // 扇形（プレイヤー方向）
    Square,     // 塗り正方形（中心含む・地点AoE向け）
    Grid,       // 格子状（市松：範囲内の1マスおき）
    Row,        // 横列（同じ行を端から端まで）
    Column,     // 縦列（同じ列を端から端まで）
    Knight,     // 桂馬（縦2横1・縦1横2の8マス。range・minRange は見ない）
    RowSpan,    // 中心と同じ行で、左右に range マスまで（炎の壁）
};

