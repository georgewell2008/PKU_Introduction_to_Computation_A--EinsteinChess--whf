#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include "savefile.h"
#include "readsaves.h"
#include "game.h"
#include "bots/bot.h"

void movepiece(int board[size][size], position oldpos, position newpos) //棋子移动和更新棋盘
{
	int x_old = oldpos.x - 1;
	int y_old = oldpos.y - 1;
	int x_new = newpos.x - 1;
	int y_new = newpos.y - 1;
	int piece = board[x_old][y_old];

	board[x_old][y_old] = 0;
	board[x_new][y_new] = piece;
}

void printboard(int board[size][size])
{
	std::cout << "   ";

	for (int col = 1; col <= size; ++col)
	{
		std::cout << std::setw(3) << col;
	}
	std::cout << '\n';

	for (int row = 1; row <= size; ++row)
	{
		std::cout << std::setw(3) << row;
		for (int col = 1; col <= size; ++col)
		{
			int piece = board[row - 1][col - 1];
			if (piece > 0)
			{
				std::cout << " R" << piece;
			}
			else if (piece < 0)
			{
				std::cout << " B" << -piece;
			}
			else
			{
				std::cout << "  .";
			}
		}
		std::cout << '\n';
	}
}

bool winchecker(const int board[size][size], bool color) //输赢判断
{
	if (color && board[size - 1][size - 1] > 0)
		return true;
	if (!color && board[0][0] < 0)
		return true;
	bool red_left = false;
	bool blk_left = false;
	for (int row = 1; row <= size; row++)
	{
		for (int col = 1; col <= size; col++)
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

bool writeboard(int board[size][size], bool color, const std::vector<int> &savedNumbers) //写入初始布局--ai
{
	const position slots[] = {{1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2}, {3, 1}};
	bool used[7]{};
	std::vector<int> num;
	std::cout << (color ? "Red" : "Black") << " setup: enter one piece number per line.\n";
	for (position slot : slots)
	{
		if (!color)
		{
			slot.x = size + 1 - slot.x;
			slot.y = size + 1 - slot.y;
		}
		while (true)
		{
			std::cout << "(" << slot.x << ", " << slot.y << ") Available:";
			for (int number = 1; number <= 6; ++number)
			{
				if (!used[number])
				{
					std::cout << ' ' << number;
				}
			}
			std::cout << " > ";
			int number;
			if (num.size() < savedNumbers.size())
			{
				// 已选的格子回显原编号，从第一个未选的格子开始读输入。
				//为了兼容存档
				number = savedNumbers[num.size()];
				std::cout << number << '\n';
				if (number < 1 || number > 6 || used[number])
				{
					std::cout << "Invalid setup save.\n";
					return false;
				}
			}
			else
			{
				std::string line;
				if (!std::getline(std::cin, line))
				{
					return false;
				}
				if (line == "Save")
				{
					save_in_writeboard(num, color);
					return false;
				}

				std::istringstream input(line);
				char extra;
				if (!(input >> number) || number < 1 || number > 6 || used[number] || (input >> extra))
				{
					std::cout << "Illegal Piece.Try again:\n";
					continue;
				}
			}
			board[slot.x - 1][slot.y - 1] = color ? number : -number;
			num.push_back(number);
			used[number] = true;
			break;
		}
	}
	return true;
}

bool choose_side(void)
{
	std::cout << "Choose your side:\n";
	std::cout << "Enter 1 for Red\n";
	std::cout << "Enter 0 for Black\n";
	bool side;
	std::string line;
	while (1)
	{
		std::getline(std::cin, line);
		if (line == "0")
		{
			side = 0;
		}
		else if (line == "1")
		{
			side = 1;
		}
		else
		{
			std::cout << "Illegal.Try again:";
			continue;
		}
		break;
	}
	return side;
}

int main()
{
Restart:
	int dice = 0;
	int piece = 0;
	bool usercolor;
	int round = 0;
	bool color = true;
	bool color_choosed = false;
	bool writed = false;
	std::vector<int> savedNumbers;
	int board[size][size] =
	    {{1, 2, 3, 0, 0},
		 {4, 5, 0, 0, 0},
		 {6, 0, 0, 0, -6},
		 {0, 0, 0, -4, -5},
		 {0, 0, -3, -2, -1}};

	std::cout << R"(
###################################################


      +-------+-------+-------+-------+-------+
      |  R1   |  R2   |  R3   |       |       |
      +-------+-------+-------+-------+-------+
      |  R4   |  R5   |       |       |       |
      +-------+-------+-------+-------+-------+
      |  R6   |       |   *   |       |  B6   |
      +-------+-------+-------+-------+-------+
      |       |       |       |  B4   |  B5   |
      +-------+-------+-------+-------+-------+
      |       |       |  B3   |  B2   |  B1   |
      +-------+-------+-------+-------+-------+
                     ╭─────────╮
                     │ ●     ● │
                     │    ●    │
                     │ ●     ● │
                     ╰─────────╯
                   E I N S T E I N

        [n] New Game  [s] Read Save  [q] Quit
)";

	int mode = Ask();
	if (mode == -1)
	{
		return 0;
	}
	else if (mode == 1) //选择存档
	{
		std::string name = choosesave();
		if (name.empty())
			return 0;
		std::vector<int> gamestate = readsave(name);
		if (gamestate.empty())
		{
			std::cout << "Invalid save.\n";
			return 0;
		}
		if (gamestate[0] == -100)
		{
			int temp = 1;
			for (int row = 1; row <= size; row++)
			{
				for (int col = 1; col <= size; col++)
				{
					board[row - 1][col - 1] = gamestate[temp];
					temp++;
				}
			}
			writed = true;
			dice = gamestate[temp];
			temp++;
			piece = gamestate[temp];
			temp++;
			usercolor = gamestate[temp];
			color = usercolor;
			temp++;
			color_choosed = true;
			round = gamestate[temp];
			temp++;
		}
		if (gamestate[0] == -200)
		{
			int temp = 1;
			for (int row = 1; row <= size; row++)
			{
				for (int col = 1; col <= size; col++)
				{
					board[row - 1][col - 1] = gamestate[temp];
					temp++;
				}
			}
			writed = true;
			dice = gamestate[temp];
			temp++;
			usercolor = gamestate[temp];
			color = usercolor;
			temp++;
			color_choosed = true;
			round = gamestate[temp];
			temp++;
		}
		if (gamestate[0] == -300)
		{
			if (gamestate.size() < 2 || gamestate.size() > 8 ||
			    (gamestate.back() != 0 && gamestate.back() != 1))
			{
				std::cout << "Invalid setup save.\n";
				return 0;
			}
			usercolor = gamestate.back();
			color_choosed = true;
			savedNumbers.assign(gamestate.begin() + 1, gamestate.end() - 1);
		}
	}

	if (!color_choosed)
	{
		usercolor = choose_side(); //这是选边阶段
		color_choosed = true;
	}

	std::mt19937 rng{std::random_device{}()};
	std::uniform_int_distribution<int> roll(1, 6);

	if (!writed && !writeboard(board, usercolor, savedNumbers)) //这里让玩家选棋盘
	{
		goto Reply;
	}

	while (1)
	{
		if (color == usercolor)
		{
			std::cout << "\n\n\n";
		}
		if (round % 2 == 0)
			std::cout << "Round: " << round / 2 + 1 << '\n';
		printboard(board);

		if (dice == 0)
			dice = roll(rng); //游戏最后清空dice
		std::cout << "Dice: " << dice << '\n';

		std::vector<int> candidate = findcandidates(dice, board, color); //注意：这里的candidate只会返回正数

		position from = {0, 0};
		position to = {0, 0};

		if (color == usercolor) //这个if里面是人走流程
		{
			if (piece == 0) //为了兼容存档
			{
				std::cout << "choose your piece: ";
				for (int x : candidate)
				{
					std::cout << (color ? x : -x) << " ";
				}
				std::cout << '\n';
				bool legalPiece = false;
				while (1) //读入选择棋子，不合法重新选
				{
					std::string line;
					if (!std::getline(std::cin, line))
					{
						return 0;
					}

					if (line == "Save")
					{
						save_in_choosepiece(board, dice, usercolor, round);
						goto Reply;
					}

					std::istringstream input(line);
					char extra;
					if ((input >> piece) && !(input >> extra))
					{
						for (int number : candidate)
						{
							if (piece == (color ? number : -number))
							{
								legalPiece = true;
								break;
							}
						}
					}
					if (!legalPiece) //判断是否合法棋子
					{
						std::cout << "Illegal Piece.Try again:\n";
						continue;
					}
					break;
				}
			} //我们让用户自己输入负数，避免了candidate的正数问题

			for (int row = 1; row <= size; row++)
			{
				for (int col = 1; col <= size; col++)
				{
					if (board[row - 1][col - 1] == piece)
					{
						from.x = row;
						from.y = col;
					}
				}
			} //这里就是findpos函数，就不改了

			std::vector<position> moves = findmoves(piece, board, color);
			if (moves.empty())
			{
				std::cout << "this piece is unable to move!\n";
				break;
			}
			else
			{
				for (position pos : moves)
				{
					std::cout << "(" << pos.x << "," << pos.y << ")" << '\n';
				}
				std::cout << "choose a position: ";
			}

			bool legalMove = false;
			while (1) //读入选择位置，不合法重新选
			{
				std::string line;
				if (!std::getline(std::cin, line))
				{
					return 0;
				}

				if (line == "Save")
				{
					save_in_choosemove(board, dice, piece, usercolor, round);
					goto Reply;
				}

				std::istringstream input(line);
				char extra;
				if ((input >> to.x >> to.y) && !(input >> extra))
				{
					for (position pos : moves)
					{
						if (pos.x == to.x && pos.y == to.y)
						{
							legalMove = true; //能在moves里找到的就是好的
							break;
						}
					}
				}
				if (!legalMove) //判断是否合法移动
				{
					std::cout << "Illegal Move.Try again:\n";
					continue;
				}
				break;
			}
		}
		else //这是bot流程
		{
			Move botans = botmove(candidate, board, color);
			from = botans.from;
			to = botans.to;
		}

		movepiece(board, from, to);
		if (color != usercolor)
		{
			std::cout << "The bot moved ";
			if (usercolor)
			{
				std::cout << "B" << (-board[to.x - 1][to.y - 1]);
			}
			else
			{
				std::cout << "R" << board[to.x - 1][to.y - 1];
			}
			std::cout << " from ";
			std::cout << "(" << from.x << "," << from.y << ")" << " to ";
			std::cout << "(" << to.x << "," << to.y << ")" << '\n';
		}

		if (winchecker(board, color))
		{
			if (color)
			{
				printboard(board);
				std::cout << "Red is the winner!\n";
			}
			else
			{
				printboard(board);
				std::cout << "Black is the winner!\n";
			}
			break;
		}
		round++;
		color = !color;
		dice = 0;
		piece = 0;
	}
Reply:
	goto Restart;
}