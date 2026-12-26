#pragma once
#include <algorithm>
#include <array>
#include "../game.h"

namespace bot_detail
{

inline int distanceToGoal(position pos, bool color)
{
	// 红方去右下角，黑方去左上角。可以走斜线，所以取较大的坐标差。
	if (color)
		return std::max(size - pos.x, size - pos.y);
	return std::max(pos.x - 1, pos.y - 1);
}

// 下标是棋子编号。一个骰点贡献 1/6；出现两个候选时，各分一半。
inline std::array<double, 7> moveProbabilities(const int board[size][size], bool color)
{
	std::array<double, 7> probability{};
	for (int dice = 1; dice <= 6; ++dice)
	{
		auto candidates = findcandidates(dice, board, color);
		for (int number : candidates)
			probability[number] += 1.0 / (6 * candidates.size());
	}
	return probability;
}

inline double weightedDistance(const int board[size][size], bool color,
                               const std::array<double, 7> &probability)
{
	double distance = 0;
	for (int number = 1; number <= 6; ++number)
	{
		if (probability[number] == 0)
			continue;
		int piece = color ? number : -number;
		distance += probability[number] * distanceToGoal(findpos(board, piece), color);
	}
	return distance;
}

// 返回敌方最后一枚棋的带符号编号；没有或还有多枚时返回 0。
inline int lastEnemyPiece(const int board[size][size], bool color)
{
	int last = 0;
	for (int r = 0; r < size; ++r)
		for (int c = 0; c < size; ++c)
		{
			int piece = board[r][c];
			if (piece == 0 || (piece > 0) == color)
				continue;
			if (last != 0)
				return 0;
			last = piece;
		}
	return last;
}

inline bool winsAt(const int board[size][size], position to, bool color, int lastEnemy)
{
	return distanceToGoal(to, color) == 0 ||
	       (lastEnemy != 0 && board[to.x - 1][to.y - 1] == lastEnemy);
}

inline void tryMove(const int board[size][size], Move move, int next[size][size])
{
	for (int r = 0; r < size; ++r)
		std::copy(board[r], board[r] + size, next[r]);
	next[move.to.x - 1][move.to.y - 1] = board[move.from.x - 1][move.from.y - 1];
	next[move.from.x - 1][move.from.y - 1] = 0;
}

// 对手走完，轮到我方。数出有多少骰点允许我方直接获胜，一个点数最多计一次。
inline int winningDice(const int board[size][size], bool color)
{
	bool winningPiece[7]{};
	int lastEnemy = lastEnemyPiece(board, color);
	for (int number = 1; number <= 6; ++number)
	{
		int piece = color ? number : -number;
		for (position to : findmoves(piece, board, color))
			if (winsAt(board, to, color, lastEnemy))
			{
				winningPiece[number] = true;
				break;
			}
	}
	int count = 0;
	for (int dice = 1; dice <= 6; ++dice)
		for (int number : findcandidates(dice, board, color))
			if (winningPiece[number])
			{
				++count;
				break;
			}
	return count;
}

inline double evaluate(const int board[size][size], bool color)
{
	double own = weightedDistance(board, color, moveProbabilities(board, color));
	double enemy = weightedDistance(board, !color, moveProbabilities(board, !color));
	// 把距离优势映射到 0～1。它是估分；直接获胜的分支才确定得 1 分。
	double distanceScore = 0.5 + (enemy - own) / (2.0 * (size - 1));
	double winChance = winningDice(board, color) / 6.0;
	return winChance + (1.0 - winChance) * distanceScore;
}

// 所有分数都从我方视角算。对手掷完骰子后，会选择让这个分数最低的回应。
inline double afterEnemyReply(const int board[size][size], bool ownColor)
{
	bool enemyColor = !ownColor;
	int lastOwn = lastEnemyPiece(board, enemyColor);
	std::array<double, 7> replyScore;
	replyScore.fill(1.0);
	for (int number = 1; number <= 6; ++number)
	{
		int piece = enemyColor ? number : -number;
		position from = findpos(board, piece);
		for (position to : findmoves(piece, board, enemyColor))
		{
			if (winsAt(board, to, enemyColor, lastOwn))
			{
				replyScore[number] = 0;
				break;
			}
			int next[size][size];
			tryMove(board, {from, to}, next);
			replyScore[number] = std::min(replyScore[number], evaluate(next, ownColor));
		}
	}

	double total = 0;
	for (int dice = 1; dice <= 6; ++dice)
	{
		double worst = 1.0;
		for (int number : findcandidates(dice, board, enemyColor))
			worst = std::min(worst, replyScore[number]);
		total += worst;
	}
	return total / 6.0;
}

} // namespace bot_detail

inline Move botmove(std::vector<int> candidate, const int board[size][size], bool color)
{
	int lastEnemy = bot_detail::lastEnemyPiece(board, color);
	Move bestMove{};
	double bestScore = -1.0;
	for (int number : candidate)
	{
		int piece = color ? number : -number;
		position from = findpos(board, piece);
		for (position to : findmoves(piece, board, color))//枚举所有合法移动
		{
			if (bot_detail::winsAt(board, to, color, lastEnemy))//如果直接赢就直接返回
				return {from, to};
			int next[size][size];
			bot_detail::tryMove(board, {from, to}, next);
			double score = bot_detail::afterEnemyReply(next, color);
			if (score > bestScore)//循环找最优移动
			{
				bestScore = score;
				bestMove = {from, to};
			}
		}
	}
	return bestMove;
}
