#pragma once
#include "game.h"
void movepiece(int board[BOARD_SIZE][BOARD_SIZE], position oldpos, position newpos) //棋子移动和更新棋盘
{
	int x_old = oldpos.x - 1;
	int y_old = oldpos.y - 1;
	int x_new = newpos.x - 1;
	int y_new = newpos.y - 1;
	int piece = board[x_old][y_old];

	board[x_old][y_old] = 0;
	board[x_new][y_new] = piece;
}

bool winchecker(const int board[BOARD_SIZE][BOARD_SIZE], bool color) //输赢判断
{
	if (color && board[BOARD_SIZE - 1][BOARD_SIZE - 1] > 0)
		return true;
	if (!color && board[0][0] < 0)
		return true;
	bool red_left = false;
	bool blk_left = false;
	for (int row = 1; row <= BOARD_SIZE; row++)
	{
		for (int col = 1; col <= BOARD_SIZE; col++)
		{
			if (board[row - 1][col - 1] < 0)
			{
				blk_left = true;
			}
			if (board[row - 1][col - 1] > 0)
			{
				red_left = true;
			}
		}
	}
	if (color && !blk_left)
		return true;
	if (!color && !red_left)
		return true;

	return false;
}
/*
26.12.22 10:49
#包含走棋后修改局面的函数和胜利判定函数
*/