#pragma once
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "game.h"

inline void save_in_writeboard(std::vector<int> num, bool usercolor)
{
	while (1)
	{
		std::cout << "请输入存档名（不用加 .txt) (同名存档会被覆盖):";
		std::string name;
		if (!std::getline(std::cin, name))
		{
			return;
		}

		if (name.empty())
		{
			std::cout << "没有输入存档名\n";
			continue;
		}

		std::ofstream out("saves/" + name + ".txt");
		if (!out)
		{
			std::cout << "创建存档失败\n";
			continue;
		}

		out << "save_in_writeboard\n";
		for (int x : num)
		{
			out << x << '\n';
		}
		out << usercolor;

		break;
	}
}

inline void save_in_choosepiece(const int board[size][size], int dice, bool usercolor, int round)
{
	while (1)
	{
		std::cout << "请输入存档名（不用加 .txt) (同名存档会被覆盖):";
		std::string name;
		if (!std::getline(std::cin, name))
		{
			return;
		}

		if (name.empty())
		{
			std::cout << "没有输入存档名\n";
			continue;
		}

		std::ofstream out("saves/" + name + ".txt");
		if (!out)
		{
			std::cout << "创建存档失败\n";
			continue;
		}

		out << "save_in_choosepiece\n";

		for (int row = 1; row <= size; row++)
		{
			for (int col = 1; col <= size; col++)
			{
				out << board[row - 1][col - 1] << '\n';
			}
		}

		out << dice << '\n'
		    << usercolor << '\n'
		    << round;

		break;
	}
}

inline void save_in_choosemove(const int board[size][size], int dice, int piece, bool usercolor, int round)
//-100
{
	while (1)
	{
		std::cout << "请输入存档名（不用加 .txt) (同名存档会被覆盖):";
		std::string name;

		if (!std::getline(std::cin, name))
		{
			return;
		}

		if (name.empty())
		{
			std::cout << "没有输入存档名\n";
			continue;
		}

		std::ofstream out("saves/" + name + ".txt");
		if (!out)
		{
			std::cout << "创建存档失败\n";
			continue;
		}

		out << "save_in_choosemove\n";

		for (int row = 1; row <= size; row++)
		{
			for (int col = 1; col <= size; col++)
			{
				out << board[row - 1][col - 1] << '\n';
			}
		}

		out << dice << '\n'
		    << piece << '\n'
		    << usercolor << '\n'
		    << round;

		break;
	}
}
/*
分3类存储棋盘状态
*/
