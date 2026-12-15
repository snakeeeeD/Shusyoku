#pragma once
#include "Point.h"   // 画面の上の点
#include <DirectXMath.h>
#include <vector>
#include <string>

#include "GameObject.h"

using namespace DirectX;

// マスの種類
enum class CellType
{
	Empty,
	Player,
	Enemy,
	Boss,
	Wall
};

struct TileEffect {
	std::string id = "";
	int value = 0;
	int duration = 0;
	bool persistent = false;
	bool active = false;
	int hazardTurns = 0;
	bool enemyOwned = false;
	int grown = 0;   // 自分の罠：育った回数（上限3）
	int fuse = 0;    // 自分の罠：導火線（敵が隣にいる間進む。3で自分で起爆）
};

struct Cell
{
	CellType type;
	GameObject gameObject;
	TileEffect tileEffect;
	int faith = 0;   // 信仰（聖地型）。0～10、10で聖域。ルールは Faith.h
};

class GridMap
{
public:
	GridMap();
	~GridMap();


	struct ClickResult
	{
		Cell* cell;
		int col;
		int row;
	};

	void Init(int cols, int rows, float cellSize);
	void Draw(class SpriteRenderer* renderer);
	void SetCellType(int col, int row, CellType type);
	

	int GetCols() const { return m_cols; }
	int GetRows() const { return m_rows; }
	Cell& GetCell(int col, int row) { return m_cells[row][col]; }

	ClickResult GetClickedCell(Point mousePos);

	ClickResult GetClickedCell3D(Point mousePos,
		const XMMATRIX& viewMatrix,
		const XMMATRIX& projMatrix,
		int screenWidth, int screenHeight);

private:
	int m_cols;
	int m_rows;
	int m_cellSize;
	int m_offsetX;
	int m_offsetY;

	std::vector<std::vector<Cell>> m_cells;


};
