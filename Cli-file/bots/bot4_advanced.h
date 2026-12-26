#pragma once
#include "bot3_stanard.h"
#include <cmath>

namespace three_ply
{
struct Features
{
	int frontDistance = size;
	int pieceCount = 0;
	int winDice = 0;
	int advanceDice = 0;
	int captureFrontDice = 0;
};

inline Features measure(const int board[size][size], bool color)
{
	using bot3_detail::distanceToGoal;
	Features f;
	int enemyDistance = size;
	for (int r = 1; r <= size; ++r)
		for (int c = 1; c <= size; ++c)
		{
			int piece = board[r - 1][c - 1];
			if (piece == 0)
				continue;
			if ((piece > 0) == color)
			{
				++f.pieceCount;
				f.frontDistance = std::min(f.frontDistance, distanceToGoal({r, c}, color));
			}
			else
				enemyDistance = std::min(enemyDistance, distanceToGoal({r, c}, !color));
		}

	bool wins[7]{}, advances[7]{}, capturesFront[7]{};
	int lastEnemy = bot3_detail::lastEnemyPiece(board, color);
	for (int number = 1; number <= 6; ++number)
	{
		int piece = color ? number : -number;
		for (position to : findmoves(piece, board, color))
		{
			int target = board[to.x - 1][to.y - 1];
			wins[number] |= bot3_detail::winsAt(board, to, color, lastEnemy);
			advances[number] |= distanceToGoal(to, color) < f.frontDistance;
			capturesFront[number] |= target != 0 && (target > 0) != color &&
			                         distanceToGoal(to, !color) == enemyDistance;
		}
	}

	// 即使两枚候选棋都能完成同一件事，该骰点也只计一次。
	for (int dice = 1; dice <= 6; ++dice)
	{
		bool win = false, advance = false, capture = false;
		for (int number : findcandidates(dice, board, color))
		{
			win |= wins[number];
			advance |= advances[number];
			capture |= capturesFront[number];
		}
		f.winDice += win;
		f.advanceDice += advance;
		f.captureFrontDice += capture;
	}
	return f;
}

// 推进机会按前锋距离折算；系数 5.0 经换色配对对弈选定。
inline double positionValue(const Features &f)
{
	return -0.55 * f.frontDistance + 5.0 * f.advanceDice / (6.0 * f.frontDistance)
	       + 1.0 * f.captureFrontDice / 6.0 + 0.08 * f.pieceCount;
}

// 搜索会提前处理终局，只对双方都有棋、前锋距离大于零的局面调用。
inline double evaluate(const int board[size][size], bool color)
{
	Features own = measure(board, color);
	Features enemy = measure(board, !color);
	double immediateWin = own.winDice / 6.0;
	// 本方先走，能立刻赢的骰点直接得 1；敌方的赢棋骰点作为威胁计分。
	double advantage = positionValue(own) - positionValue(enemy) - 1.5 * enemy.winDice / 6.0;
	double estimate = 1.0 / (1.0 + std::exp(-advantage));
	return immediateWin + (1.0 - immediateWin) * estimate;
}

// 对每枚棋求最佳走法，再按骰点取平均。reply 负责计算对方回合的分数。
template <class Reply>
inline double averageBestMove(const int board[size][size], bool color, const Reply &reply)
{
	int lastEnemy = bot3_detail::lastEnemyPiece(board, color);
	std::array<double, 7> pieceScore{};
	for (int number = 1; number <= 6; ++number)
	{
		int piece = color ? number : -number;
		position from = findpos(board, piece);
		for (position to : findmoves(piece, board, color))
		{
			if (bot3_detail::winsAt(board, to, color, lastEnemy))
			{
				pieceScore[number] = 1.0;
				break;
			}
			int next[size][size];
			bot3_detail::tryMove(board, {from, to}, next);
			double score = 1.0 - reply(next, !color);
			pieceScore[number] = std::max(pieceScore[number], score);
		}
	}

	// 同一枚棋可能被多个骰点选中，上面只搜索一次。每个骰点选最优候选。
	double total = 0;
	for (int dice = 1; dice <= 6; ++dice)
	{
		double best = 0;
		for (int number : findcandidates(dice, board, color))
			best = std::max(best, pieceScore[number]);
		total += best;
	}
	return total / 6.0;
}
inline double beforeRoll(const int board[size][size], bool color, int movesLeft)
{
	if (movesLeft == 0)
		return evaluate(board, color);
	return averageBestMove(board, color, [movesLeft](const int next[][size], bool side)
	{
		return beforeRoll(next, side, movesLeft - 1);
	});
}

// 首层骰点已知，只枚举候选棋。Bot4 和 Bot5 共用走法与胜负判定。
template <class Reply>
inline Move chooseMove(const std::vector<int> &candidate, const int board[size][size],
                       bool color, const Reply &reply)
{
	int lastEnemy = bot3_detail::lastEnemyPiece(board, color);
	Move bestMove{};
	double bestScore = -1;
	for (int number : candidate)
	{
		int piece = color ? number : -number;
		position from = findpos(board, piece);
		for (position to : findmoves(piece, board, color))
		{
			if (bot3_detail::winsAt(board, to, color, lastEnemy))
				return {from, to};
			int next[size][size];
			bot3_detail::tryMove(board, {from, to}, next);
			// 第一手骰点已知。随后搜索对方一手、我方一手。
			double score = 1.0 - reply(next, !color);
			if (score > bestScore)
			{
				bestScore = score;
				bestMove = {from, to};
			}
		}
	}
	return bestMove;
}
} // namespace three_ply

inline Move botmove4_advanced(const std::vector<int> &candidate, const int board[size][size], bool color)
{
	return three_ply::chooseMove(candidate, board, color, [](const int next[][size], bool side)
	{
		return three_ply::beforeRoll(next, side, 2);
	});
}
