#pragma once
#include "bots/bot.h"
#include "rules.h"
#include "storage.h"
#include <random>

#include "reply.h"

//Match 包含了一个对局的所有步骤
struct Match
{
	GameState game;
	ReplayWriter recorder; // 当前棋局的回放文件，按 Esc 回主页后仍然沿用它。
	position cursor{1, 1}, last{0, 0};//curser 光标位置 last 上一步位置
	bool active = false, finished = false;//是否结束
	std::vector<std::string> history;//历史记录
	std::string message;//当前提示
	std::mt19937 rng{std::random_device{}()};


	// i 是从 0 开始的布阵顺序。双人时 0～5 是红方，6～11 是蓝方。人机时只摆玩家一方。
	bool redSlot(int i) const
	{
		return game.pvp ? i < 6 : game.usercolor;
	}

	position slot(int i) const // 根据布阵顺序 i 返回棋盘坐标
	{
		const position slots[] = {{1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2}, {3, 1}};
		// i % 6 让双方共用这 6 个位置。蓝方取中心对称的位置，例如 i 为 6 时，(1,1) 变成 (5,5)。
		auto p = slots[i % 6];
		return redSlot(i) ? p : position{6 - p.x, 6 - p.y};
	}

	void restore(GameState state)//读取存档
	{
		recorder = ReplayWriter{};
		game = state;
		active = true;
		finished = false;
		history.clear();
		message.clear();
		last = {0, 0};
		if (game.setup)
		{
			// count 是已经摆好的枚数，total 是需要手动布阵的总枚数。
			int count = game.savedNumbers.size();
			int total = game.pvp ? 12 : 6;
			for (int i = 0; i < total; i++)
			{
				auto p = slot(i);
				// 按存档顺序摆回棋子，空位填 0。棋盘上正数表示红棋，负数表示蓝棋。
				int n = i < count ? game.savedNumbers[i] : 0;
				game.board[p.x - 1][p.y - 1] = redSlot(i) ? n : -n;
			}
			if (count < total)
			{
				// 下标从 0 开始，已经摆了 8 枚时，slot(8) 就是蓝方第 3 格。
				cursor = slot(count);
				return;
			}
			game.setup = false;
		}
		beginPlay();
	}

	// 新局摆完棋或读档续玩时，先记录局面。玩家执蓝时，电脑可能马上走第一步。
	void beginPlay()
	{
		recorder.start(game);
		start_a_round();
	}

	bool whosturn() const//根据已走步数判断轮到谁
	{
		return game.redTurn();
	}

	std::vector<int> candidates() const
	{
		return findcandidates(game.dice, game.board, whosturn());
	}

	std::vector<position> moves() const
	{
		return findmoves(game.piece, game.board, whosturn());
	}

	void applymove(Move move)//进行一步
	{
		history.push_back(moveText(game, move));
		movepiece(game.board, move.from, move.to);
		// 判胜后会直接返回，所以先写下这一步，此时骰点也还没有清零。
		recorder.append(game.dice, move);

		last = move.to;
		if (winchecker(game.board, whosturn()))
		{
			finished = true;
			active = false;
			message = whosturn() ? "Red wins!" : "Blue wins!";
			return;
		}
		game.round++;
		game.dice = 0;
		game.piece = 0;
	}

	// 推进对局，直到需要玩家操作或棋局结束。
	void start_a_round()
	{
		while (!finished)
		{
			if (!game.dice)
				game.dice = std::uniform_int_distribution<int>(1, 6)(rng);
			auto allowed = candidates();
			// 双人时每步都等键盘输入。人机时只有轮到玩家才返回，否则由下面的 Bot 走一步。
			if (game.pvp || whosturn() == game.usercolor)
			{
				// 候选编号都是正数。轮到蓝方时取负号，才能在棋盘上找到蓝棋。
				int n = whosturn() ? allowed.front() : -allowed.front();
				// 读档时如果已经选了棋子，光标就放在第一个合法落点，否则放在第一枚可选棋上。
				cursor = game.piece ? moves().front() : findpos(game.board, n);
				return;
			}
			applymove(botmove(game.level, allowed, game.board, whosturn()));
		}
	}

	// 布阵时，检查当前一方是否还能使用编号 n。
	bool available(int n) const
	{
		const auto &used = game.savedNumbers;
		// 双人模式轮到蓝方布阵时，跳过红方的 6 个编号。双方都可以各摆一枚同号棋。
		auto first = used.begin() + (game.pvp && !game.setupRed() ? 6 : 0);
		return std::find(first, used.end(), n) == used.end();
	}

	void placepiece(int n)
	{
		auto &used = game.savedNumbers;
		if (!game.setup || n < 1 || n > 6)
			return;
		if (!available(n))
		{
			message = "Number already placed.";
			return;
		}
		// 先判断颜色再记录编号。双人模式下，红方第 6 枚写入 savedNumbers 后，setupRed() 就会变成 false。
		game.board[cursor.x - 1][cursor.y - 1] = game.setupRed() ? n : -n;//把棋子放到棋盘里
		used.push_back(n);
		message.clear();
		// 双人摆满 12 枚才开局。双人模式下红方刚摆完时，下面的 slot(6) 会把光标移到蓝方第一格。
		if (used.size() == (game.pvp ? 12 : 6))
		{
			game.setup = false;
			beginPlay();
		}
		else
			cursor = slot(used.size());
	}

	void randomSetup() // 按 0 时，只打乱当前一方还没用过的编号，逐个补到空位上。
	{
		std::vector<int> remaining;
		for (int n = 1; n <= 6; ++n)
			if (available(n))
				remaining.push_back(n);
		std::shuffle(remaining.begin(), remaining.end(), rng);
		for (int n : remaining)
			placepiece(n);
	}

	//处理在棋盘上按 Enter 的操作 根据piece判断到哪一步
	void confirmEnter()
	{
		if (!game.piece)//选棋子
		{
			int n = game.board[cursor.x - 1][cursor.y - 1];
			auto allowed = candidates();
			// 依次检查格子是否为空、棋子颜色是否属于当前走棋方、编号是否符合骰点。
			if (!n || (n > 0) != whosturn() || std::find(allowed.begin(), allowed.end(), std::abs(n)) == allowed.end())
			{
				message = "Choose a piece allowed by the die.";
				return;
			}
			game.piece = n;
			cursor = moves().front();
			message.clear();
			return;
		}
		for (auto p : moves())//选走法
			if (same(p, cursor))
			{
				message.clear();
				applymove({findpos(game.board, game.piece), cursor});
				if (!finished)
					start_a_round();
				return;
			}
		message = "Choose a gray destination.";
	}
};
/*
---------------------------------------------------------------------
2026.12.20 12:05
match用于实现一个对局
#label 把棋盘里的数字变成显示文字
##coord 把位置变成字符串
### same 判断是否位置重合

struct Match {}: 包含了一个对局的所有步骤

game 对局状态
cursor 光标位置
active finish 对局是否结束/继续
history 历史记录
message 提示词

#restore() 读取存档或者新对局
##whosturn() 判断轮到谁了
###candidates，moves 调用game里面的同名函数
####applymove() 下一步。改变棋盘，输出历史记录，判断输赢
#####start_a_round() 完成一回合的流程，包括人走，bot走，掷骰子
######placepiece() 布局阶段函数
####### confirmEnter() 在对局阶段按Enter可能有多重含义，用于判断Enter作用并执行
----------------------------------------------------------------------
*/
