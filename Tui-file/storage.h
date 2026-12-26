#pragma once
#include <algorithm>
#include <charconv>
#include <iomanip>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "bots/bot.h"

namespace fs = std::filesystem;

inline bool validSaveName(const std::string &name)//这个函数检查存档名是否合规
{
	// 存档名只能是文件名，不允许通过路径写到 saves 之外。
	return name.find_first_not_of(" \t") != std::string::npos &&//不能全空格
	       name.find_first_of("/\\:") == std::string::npos &&//不能有/\：
	       name.find('\0') == std::string::npos;
}

//这个函数检查 saves 文件夹是否存在。如果没有，就尝试创建它
inline bool ensureSaveDirectory()
{
	std::error_code ec;
	fs::create_directories("saves", ec);
	return !ec;
}

//写存档 .txt
inline bool writeSave(const std::string &name, const std::string &content)
{
	if (!validSaveName(name) || !ensureSaveDirectory())
		return false;

	const fs::path target = fs::u8path("saves/" + name + ".txt");
	const fs::path tempDir = fs::u8path("saves/" + name + ".tmp");// 创建专用临时目录.tmp，避免覆盖已有的临时文件。临时文件和原档在同一磁盘。
	std::error_code ec;
	if (!fs::create_directory(tempDir, ec))
		return false;

	const fs::path temp = tempDir / "data";//temp目录下的data
	std::ofstream out(temp);//如果 data 还不存在，而且文件打开成功，程序就会创建一个空文件
	out << content;
	out.close();

	// 关闭时也可能发生写入错误。只有完整写入后才替换旧档。
	bool success = false;
	if (out)
	{
		fs::rename(temp, target, ec);//把存档移动到saves
		success = !ec;
	}
	if (!success)
		fs::remove(temp, ec);
	fs::remove(tempDir, ec);
	return success;
}

    //Gamestate储存了一个局面下的信息
    // 新游戏用默认棋盘。只有通过全部检查的存档才能替换当前状态。
    struct GameState
{
	int board[BOARD_SIZE][BOARD_SIZE] = {
	    {1, 2, 3, 0, 0},
	    {4, 5, 0, 0, 0},
	    {6, 0, 0, 0, -6},
	    {0, 0, 0, -4, -5},
	    {0, 0, -3, -2, -1}};
	BotLevel level = BotLevel::Bot3;
	bool pvp = false;
	bool usercolor = true; // 人机模式中玩家的颜色
	bool setup = true;             //是否在布局
	std::vector<int> savedNumbers; //布局已经落下的棋子
	int dice = 0;
	int piece = 0; //当前选中棋子
	int round = 0; // 双方已走的总步数

	bool redTurn() const//是否该红方走棋
	{
		return round % 2 == 0;
	}

	// 双人布阵前六个编号属于红方，后六个属于蓝方。
	bool setupRed() const
	{
		return pvp ? savedNumbers.size() < 6 : usercolor;
	}
};

//解析存档
/*
前两行记录对手和游戏阶段
opponent "Local PvP"	pvp对局	布阵时记录双方的棋子

save_in_writeboard	正在布阵	已放下的棋子编号、玩家颜色
save_in_choosepiece	正在选棋子	25 个棋格、骰子点数、玩家颜色、总步数
save_in_choosemove	已选棋子，正在选落点	25 个棋格、骰子点数、选中的棋子编号、玩家颜色、总步数
*/
inline std::string parseSave(std::istream &in, GameState &game)
{
	std::string type;
	if (!(in >> std::setw(32) >> type))
		return "Empty or unreadable file.";
	GameState next;
	if (type != "opponent")
		return "Missing opponent.";
	{
		std::string level;
		if (!(in >> std::quoted(level) >> std::setw(32) >> type))
			return "Missing opponent or save type.";
		if (level == "Local PvP")
			next.pvp = true;
		else if (level == "Bot1 Random")
			next.level = BotLevel::Random;
		else if (level == "Bot4 Advanced")
			next.level = BotLevel::Bot5;
		else if (level != "Bot3 Standard")
			return "Unknown opponent.";
	}
	bool setup = type == "save_in_writeboard";
	bool hasPiece = type == "save_in_choosemove";
	if (!setup && !hasPiece && type != "save_in_choosepiece")
		return "Unknown save type.";

	// 每个字段都必须是完整的整数，例如 3abc、1.5 和过大的整数都不能接受。
	const int cells = BOARD_SIZE * BOARD_SIZE;
	const std::size_t expected = setup ? (next.pvp ? 13 : 7) : cells + (hasPiece ? 4 : 3);
	std::vector<int> values;
	std::string token;
	// 限制单个字段的长度，避免损坏文件中连续的大段字符占满内存。
	while (in >> std::setw(32) >> token)
	{
		if (token.size() == 32)
			return "Field too long.";
		if (values.size() >= expected)
			return "Unexpected extra data.";
		int value;
		const char *end = token.data() + token.size();
		auto result = std::from_chars(token.data(), end, value);
		if (result.ec != std::errc{} || result.ptr != end)
			return "Invalid integer.";
		values.push_back(value);
	}
	if (in.bad() || !in.eof())
		return "Read error.";
	if (values.empty() || (!setup && values.size() != expected))
		return "Incomplete save.";

	next.setup = setup;
	int side = setup ? values.back() : values[expected - 2];
	if (side != 0 && side != 1)
		return "Invalid side.";
	if (!next.pvp)
		next.usercolor = side == 1;
	if (setup)
	{
		values.pop_back(); // 布阵存档最后一个数是玩家阵营
		next.savedNumbers = values;
		if (next.pvp && (values.size() == 12 || side != next.setupRed()))
			return "Invalid setup progress.";
		bool used[2][7]{};
		for (std::size_t i = 0; i < values.size(); ++i)
		{
			int number = values[i];
			if (number < 1 || number > 6 || used[i / 6][number])
				return "Invalid setup numbers.";
			used[i / 6][number] = true;
		}
		game = next;
		return "";
	}

	// 正负号区分双方，同一个编号可以红黑各有一枚。
	bool used[13]{};
	bool red = false, black = false;
	for (int i = 0; i < cells; ++i)
	{
		int piece = values[i];
		if (piece < -6 || piece > 6)
			return "Piece outside range.";
		if (piece != 0 && used[piece + 6])
			return "Duplicate piece.";
		used[piece + 6] = true;
		red = red || piece > 0;
		black = black || piece < 0;
		next.board[i / BOARD_SIZE][i % BOARD_SIZE] = piece;
	}
	if (!red || !black || next.board[0][0] < 0 || next.board[BOARD_SIZE - 1][BOARD_SIZE - 1] > 0)
		return "Finished or invalid board.";

	next.dice = values[cells];
	if (next.dice < 1 || next.dice > 6)
		return "Invalid die.";
	next.round = values.back();
	// 每方初始到目标的横纵距离之和为 40，每步至少减少 1，未结束时双方至少各剩 1。
	// 只能在玩家回合存档，红方先行，所以红方存档步数为偶数。
	if (next.round < 0 || next.round > 78 || next.redTurn() != side)
		return "Invalid turn count.";

	if (hasPiece)
	{
		next.piece = values[cells + 1];
		auto candidates = findcandidates(next.dice, next.board, next.redTurn());
		bool legal = false;
		for (int number : candidates)
			if (next.piece == (next.redTurn() ? number : -number))
				legal = true;
		if (!legal)
			return "Illegal selected piece.";
	}

	game = next;
	return "";
}

//把局面变成字符串
inline std::string serialize(const GameState &game)
{
	std::ostringstream out;
	// 名称包含空格，用引号保存，读取时作为一个完整字段。
	out << "opponent " << std::quoted(game.pvp ? "Local PvP" : botName(game.level)) << '\n';
	if (game.setup)
	{
		out << "save_in_writeboard\n";
		for (int n : game.savedNumbers)
			out << n << '\n';
		out << game.setupRed();
	}
	else
	{
		out << (game.piece ? "save_in_choosemove\n" : "save_in_choosepiece\n");
		for (const auto &row : game.board)
			for (int n : row)
				out << n << '\n';
		out << game.dice << '\n';
		if (game.piece)
			out << game.piece << '\n';
		out << game.redTurn() << '\n'
		    << game.round;
	}
	return out.str();
}
