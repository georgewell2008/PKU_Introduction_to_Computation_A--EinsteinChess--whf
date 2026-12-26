#pragma once
#include <vector>

const int BOARD_SIZE = 5;
struct position
{
	int x;
	int y;
};

struct Move
{
	position from;
	position to;
};

inline std::vector<int> findcandidates(int dice, const int board[BOARD_SIZE][BOARD_SIZE], bool color) //0 represents black,1 represents red
//看看棋盘上还有什么棋子
{
	std::vector<int> candidate;
	bool alive_black[7]{};
	bool alive_red[7]{};

	for (int row = 1; row <= BOARD_SIZE; row++)
	{
		for (int col = 1; col <= BOARD_SIZE; col++)
		{
			int piece = board[row - 1][col - 1];
			if (piece > 0)
			{
				alive_red[piece] = true;
			}
			if (piece < 0)
			{
				alive_black[-piece] = true;
			}
		}
	}

	const bool *alive = color ? alive_red : alive_black;
	if (alive[dice])
	{
		candidate.push_back(dice);
		return candidate;
	}
	else
	{
		for (int i = dice + 1; i <= 6; i++)
		{
			if (alive[i])
			{
				candidate.push_back(i);
				break;
			}
		}
		for (int i = dice - 1; i >= 1; i--)
		{
			if (alive[i])
			{
				candidate.push_back(i);
				break;
			}
		}
		return candidate;
	}
} // candidate统一返回正数

inline std::vector<position> findmoves(int piece, const int board[BOARD_SIZE][BOARD_SIZE], bool color)
//输入棋子和颜色，输出下一步能往哪走
//piece输入时有正负号
{
	int dx_red[3] = {0, 1, 1};
	int dy_red[3] = {1, 0, 1};
	int dx_blk[3] = {-1, 0, -1};
	int dy_blk[3] = {0, -1, -1};

	std::vector<position> moves;
	auto inBoard = [](int col, int row) //to check
	{
		return col >= 1 && col <= BOARD_SIZE && row >= 1 && row <= BOARD_SIZE;
	};

	int x = 0, y = 0;
	for (int row = 1; row <= BOARD_SIZE; row++)
	{
		for (int col = 1; col <= BOARD_SIZE; col++)
		{
			if (board[row - 1][col - 1] == piece)
			{
				x = row;
				y = col;
			}
		}
	}

	if (x == 0 && y == 0)
	{
		return {};
	}

	int *dx = color ? dx_red : dx_blk;
	int *dy = color ? dy_red : dy_blk;
	for (int i = 0; i < 3; i++)
	{
		if (inBoard(x + dx[i], y + dy[i]))
		{
			moves.push_back({x + dx[i], y + dy[i]});
		}
	}
	return moves;
}

inline position findpos(const int board[BOARD_SIZE][BOARD_SIZE], int piece)
{
	position pos = {0, 0};
	for (int row = 1; row <= BOARD_SIZE; row++)
	{
		for (int col = 1; col <= BOARD_SIZE; col++)
		{
			if (board[row - 1][col - 1] == piece)
			{
				pos.x = row;
				pos.y = col;
			}
		}
	}
	return pos;
}
/*
------------------------------------------------------------
2026.12.1 19:54
这个文件里面是主要的对局功能函数。

#position结构体：对x、y的描述
##move结构体：对“一步”对描述，包含起点终点
###findcandidates()  在棋盘里面寻找dice对应的棋子，可能1个可能2个，
即寻找玩家可以合法移动的棋子
####findmoves()输入棋子和颜色，输出下一步能往哪走
##### findpos()输入棋子，告诉你它在哪
-------------------------------------------------------------
*/