#pragma once
#include "rules.h"
#include "storage.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <memory>

inline std::string label(int n)//把棋盘里的数字变成显示文字
{
	return n ? (n > 0 ? "R" : "B") + std::to_string(std::abs(n)) : "";
}
inline std::string coord(position p)//按（行，列）显示，与 position 内部顺序一致
{
	return "(" + std::to_string(p.x) + "," + std::to_string(p.y) + ")";
}
inline bool same(position a, position b)//判断位置是否重合
{
	return a.x == b.x && a.y == b.y;
}

// 对局和复盘共用一种文字棋谱。移动前读取终点，才能知道吃掉了哪枚棋。
inline std::string moveText(const GameState &g, Move move)
{
	int n = g.board[move.from.x - 1][move.from.y - 1];
	int victim = g.board[move.to.x - 1][move.to.y - 1];
	return std::to_string(g.round / 2 + 1) + ". " + label(n) + " " + coord(move.from) + " > " + coord(move.to)
	       + " [" + std::to_string(g.dice) + "]" + (victim ? " x" + label(victim) : "");
}

// 一盘棋只创建一个文件。每走一步都刷新到磁盘，中途返回主页也能看前面几步。
struct ReplayWriter
{
	std::unique_ptr<std::FILE, decltype(&std::fclose)> file{nullptr, &std::fclose};
	bool failed = false;

	// mode 记录双人或电脑难度，round 是起始步数，读档续玩时可能从蓝方开始。
	void start(const GameState &game)
	{
		file.reset();
		failed = true;
		std::error_code ec;
		fs::create_directories("replays", ec);
		if (ec)
			return;

		std::time_t now = std::time(nullptr);
		char stamp[32];
		auto local = std::localtime(&now);
		if (!local || !std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", local))
			return;

		// x 表示只创建新文件。同一秒开多局时增加序号，避免覆盖已有棋谱。
		for (int i = 1; !file; ++i)
		{
			std::ostringstream name;
			name << stamp;
			if (i > 1)
				name << '_' << std::setfill('0') << std::setw(4) << i; // 补零后按文件名排序，0010 会排在 0009 后面。
			file.reset(std::fopen(("replays/" + name.str() + ".txt").c_str(), "wx"));
			if (!file && errno != EEXIST)
				return;
		}

		std::ostringstream header;
		header << "mode " << std::quoted(game.pvp ? "Local PvP" : botName(game.level)) << ' ' << game.usercolor
		       << "\nround " << game.round << "\nboard\n";
		for (const auto &row : game.board)
		{
			for (int n : row)
				header << n << ' ';
			header << '\n';
		}
		header << "moves\n";
		failed = std::fputs(header.str().c_str(), file.get()) < 0 || std::fflush(file.get()) != 0;
	}

	void append(int dice, Move move)
	{
		// 如果漏写了一步，后面的坐标就可能对应错误的棋子，停止记录并在棋盘下方提示。
		if (failed || !file)
			return;
		int result = std::fprintf(file.get(), "%d %d %d %d %d\n", dice, move.from.x, move.from.y, move.to.x, move.to.y);
		failed = result < 0 || std::fflush(file.get()) != 0;
	}
};

// 第 0 帧是开局。以后每一帧保存走完这一步的棋盘和起终点，后退时可以直接恢复被吃的棋子。
struct ReplayFrame
{
	GameState game;
	Move move{};
	std::string description;
	bool won = false;
};

struct Replay
{
	std::vector<ReplayFrame> frames;
	int index = 0;

	// 先检查坐标，再用对局本身的选子和走法规则验证记录，防止损坏的文件导致数组越界。
	bool addMove(int dice, Move move)
	{
		const auto &previous = frames.back();
		if (previous.won || dice < 1 || dice > 6 || previous.game.round > 78)
			return false;
		auto inside = [](position p)
		{
			return p.x >= 1 && p.x <= BOARD_SIZE && p.y >= 1 && p.y <= BOARD_SIZE;
		};
		if (!inside(move.from) || !inside(move.to))
			return false;

		ReplayFrame next;
		next.game = previous.game;
		auto &g = next.game;
		bool red = g.redTurn();
		int piece = g.board[move.from.x - 1][move.from.y - 1];
		auto allowed = findcandidates(dice, g.board, red);
		if (!piece || (piece > 0) != red || std::find(allowed.begin(), allowed.end(), std::abs(piece)) == allowed.end())
			return false;
		auto moves = findmoves(piece, g.board, red);
		if (std::none_of(moves.begin(), moves.end(), [&](position p) { return same(p, move.to); }))
			return false;

		// 先记录被吃的棋子，再移动。回放只还原已走的步，不重新掷骰或调用 Bot。
		g.dice = dice;
		next.move = move;
		next.description = moveText(g, move);
		movepiece(g.board, move.from, move.to);
		next.won = winchecker(g.board, red);
		++g.round;
		frames.push_back(next);
		return true;
	}

	// 只在打开回放时读一次文件。每行的五个整数依次是骰点、起点行列、终点行列。
	std::string loadreplay(const std::string &name)
	{
		frames.clear();
		index = 0;
		std::ifstream in(fs::u8path("replays/" + name + ".txt"));
		ReplayFrame initial;
		auto &g = initial.game;
		g.setup = false;
		std::string tag, mode;
		if (!(in >> tag >> std::quoted(mode) >> g.usercolor) || tag != "mode")
			return "Invalid replay header.";
		if (mode == "Local PvP")
			g.pvp = true;
		else if (mode == botName(BotLevel::Random))
			g.level = BotLevel::Random;
		else if (mode == botName(BotLevel::Bot5))
			g.level = BotLevel::Bot5;
		else if (mode != botName(BotLevel::Bot3))
			return "Unknown opponent.";
		if (!(in >> tag >> g.round) || tag != "round" || g.round < 0 || g.round > 78 || !(in >> tag) || tag != "board")
			return "Invalid starting round.";

		// 棋子取值为 -6 到 6，整体加 6 后就能用数组下标记录是否出现过。
		bool seen[13]{};
		for (auto &row : g.board)
			for (int &n : row)
			{
				if (!(in >> n) || n < -6 || n > 6 || (n && seen[n + 6]))
					return "Invalid replay board.";
				seen[n + 6] = true;
			}
		if (winchecker(g.board, true) || winchecker(g.board, false) || !(in >> tag) || tag != "moves")
			return "Invalid starting position.";
		frames.push_back(initial);

		std::string line;
		std::getline(in, line);
		if (line.find_first_not_of(" \t\r") != std::string::npos)
			return "Invalid moves section.";
		while (std::getline(in, line))
		{
			std::istringstream row(line);
			int dice;
			Move move;
			std::string extra;
			if (!(row >> dice >> move.from.x >> move.from.y >> move.to.x >> move.to.y) || row >> extra || !addMove(dice, move))
				return "Invalid move at step " + std::to_string(frames.size()) + ".";
		}
		return in.bad() ? "Cannot read replay." : "";
	}
};
