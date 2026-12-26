#pragma once
#include "bot4_advanced.h"
#include <chrono>
#include <cstdint>
#include <unordered_map>

namespace bot5_detail
{
class Search
{
	using Clock = std::chrono::steady_clock;
	std::unordered_map<std::uint64_t, double> memo;
	const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(550);

	// 各编号固定占 5 位。零表示已被吃，1～25 表示棋盘位置。
	static std::uint64_t makeKey(const int board[][size], bool red)
	{
		std::uint64_t key = std::uint64_t(red) << 60;
		for (int row = 0; row < size; ++row)
			for (int col = 0; col < size; ++col)
			{
				int piece = board[row][col];
				if (piece == 0)
					continue;
				int slot = piece > 0 ? piece - 1 : 6 + (-piece - 1);
				key |= std::uint64_t(row * size + col + 1) << (5 * slot);
			}
		return key;
	}

	double endgame(const int board[][size], bool color)
	{
		auto key = makeKey(board, color);
		auto found = memo.find(key);
		if (found != memo.end())
			return found->second;

		// 给比赛的一秒时限留余量。中断时整手交回 Bot4，避免比较残缺分数。
		if (memo.size() >= 500000 || Clock::now() >= deadline)
			throw BudgetReached{};
		double value = three_ply::averageBestMove(board, color, [this](const int next[][size], bool side)
		{
			return endgame(next, side);
		});
		memo.emplace(key, value);
		return value;
	}

public:
	struct BudgetReached {};

	double beforeRoll(const int board[][size], bool color, int movesLeft)
	{
		int pieces = 0;
		for (int row = 0; row < size; ++row)
			for (int col = 0; col < size; ++col)
				pieces += board[row][col] != 0;
		if (pieces <= 4)
			return endgame(board, color);
		if (movesLeft == 0)
			return three_ply::evaluate(board, color);
		return three_ply::averageBestMove(board, color, [this, movesLeft](const int next[][size], bool side)
		{
			return beforeRoll(next, side, movesLeft - 1);
		});
	}
};
} // namespace bot5_detail

inline Move botmove5(const std::vector<int> &candidate, const int board[][size], bool color)
{
	try
	{
		bot5_detail::Search search; // 同一手的所有候选走法共用一张表
		return three_ply::chooseMove(candidate, board, color, [&search](const int next[][size], bool side)
		{
			return search.beforeRoll(next, side, 2);
		});
	}
	catch (const bot5_detail::Search::BudgetReached &)
	{
		return botmove4_advanced(candidate, board, color);
	}
}
