#pragma once
#include <algorithm>

// 权重先做成宏，方便用 -D 做消融/调参；稳定后可以改成 constexpr。
#ifndef BOT3_W_DIST
#define BOT3_W_DIST 0.75
#endif
#ifndef BOT3_W_COUNT
#define BOT3_W_COUNT 0.10
#endif
#ifndef BOT3_W_DANGER
#define BOT3_W_DANGER 0.15
#endif
#include <array>
#include "../game.h"

namespace bot3_detail
{

inline int distanceToGoal(position pos, bool color) //测量一个棋子要几步走到终点
{
	if (color)
		return std::max(BOARD_SIZE - pos.x, BOARD_SIZE - pos.y);
	return std::max(pos.x - 1, pos.y - 1);
}

inline std::array<double, 7> moveProbabilities(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	std::array<double, 7> probability{};
	for (int dice = 1; dice <= 6; ++dice)
	{
		auto candidates = findcandidates(dice, board, color);
		for (int number : candidates)
			probability[number] += 1.0 / (6 * candidates.size());
	}
	return probability;
} //array 1～6 存棋子被选到的概率

inline double weightedDistance(const int board[BOARD_SIZE][BOARD_SIZE], bool color,
                               const std::array<double, 7> &probability)
{
	double distance = 0;
	for (int number = 1; number <= 6; ++number)
	{
		if (probability[number] == 0)
			continue;
		int piece = color ? number : -number;
		position pos = findpos(board, piece);
		if (pos.x == 0 && pos.y == 0)
			continue;
		distance += probability[number] * distanceToGoal(pos, color);
	}
	return distance;
} //加权距离

// 返回敌方最后一枚棋的编号；没有或还有多枚时返回 0。
inline int lastEnemyPiece(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	int last = 0;
	for (int r = 0; r < BOARD_SIZE; ++r)
		for (int c = 0; c < BOARD_SIZE; ++c)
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

inline bool winsAt(const int board[BOARD_SIZE][BOARD_SIZE], position to, bool color, int lastEnemy)
{
	return distanceToGoal(to, color) == 0 ||
	       (lastEnemy != 0 && board[to.x - 1][to.y - 1] == lastEnemy);
} //判断立刻赢的走法

inline void tryMove(const int board[BOARD_SIZE][BOARD_SIZE], Move move, int next[BOARD_SIZE][BOARD_SIZE])
{
	for (int r = 0; r < BOARD_SIZE; ++r)
		std::copy(board[r], board[r] + BOARD_SIZE, next[r]); //复制副本棋盘
	next[move.to.x - 1][move.to.y - 1] = board[move.from.x - 1][move.from.y - 1];
	next[move.from.x - 1][move.from.y - 1] = 0;
} //尝试一步棋，这样才可以打分

// 对手走完，轮到我方。数出有多少骰点允许我方直接获胜，一个点数最多计一次。
inline int winningDice(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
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
} //在当前情况下，一步就赢的概率。用于对局面打分

inline int countPieces(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	int count = 0;
	for (int r = 0; r < BOARD_SIZE; ++r)
		for (int c = 0; c < BOARD_SIZE; ++c)
			if (board[r][c] != 0 && ((board[r][c] > 0) == color))
				++count;
	return count;
} //子力

// 己方数量的峰值曲线：2~3 枚最高，4 枚很近，6 枚明显更低。
inline double ownCountValue(int count)
{
	switch (count)
	{
	case 1:
		return 0.35;
	case 2:
		return 0.95;
	case 3:
		return 1.00;
	case 4:
		return 0.90;
	case 5:
		return 0.78;
	default:
		return 0.65;
	}
}

// 对方数量：越多越难对付，单调项
inline double enemyCountValue(int count)
{
	return count / 6.0;
}

inline double countScore(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	int own = countPieces(board, color);
	int enemy = countPieces(board, !color);
	return 0.5 + 0.5 * (ownCountValue(own) - enemyCountValue(enemy));
} //子力分数占10%

struct RankedPiece
{
	position pos;
	int distance;
	int number;
};

// 取离目标角最近的 3 枚棋子，按距离升序；返回实际找到的数量。
inline int topPieces(const int board[BOARD_SIZE][BOARD_SIZE], bool color, RankedPiece out[3])
{
	RankedPiece all[6];
	int n = 0;
	for (int number = 1; number <= 6; ++number)
	{
		int piece = color ? number : -number;
		position pos = findpos(board, piece);
		if (pos.x == 0 && pos.y == 0)
			continue;
		all[n++] = {pos, distanceToGoal(pos, color), number};
	}
	std::sort(all, all + n, [](const RankedPiece &a, const RankedPiece &b)
	          {
		if (a.distance != b.distance)
			return a.distance < b.distance;
		return a.number < b.number; });
	int m = std::min(n, 3);
	for (int i = 0; i < m; ++i)
		out[i] = all[i];
	return m;
} //用于评估最前方棋子被吃的概率。后方棋子被吃无所谓

// 对手在 6 个骰点中，有多少个点存在能落到 target 的合法走法。
inline int captureDiceCount(const int board[BOARD_SIZE][BOARD_SIZE], position target, bool enemyColor)
{
	int count = 0;
	for (int dice = 1; dice <= 6; ++dice)
	{
		bool canCapture = false;
		for (int number : findcandidates(dice, board, enemyColor))
		{
			int piece = enemyColor ? number : -number;
			for (position to : findmoves(piece, board, enemyColor))
				if (to.x == target.x && to.y == target.y)
				{
					canCapture = true;
					break;
				}
			if (canCapture)
				break;
		}
		if (canCapture)
			++count;
	}
	return count;
}

// color 方最靠前 3 枚棋子，被对手下一回合吃掉的加权概率。
inline double dangerOf(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	RankedPiece top[3];
	int n = topPieces(board, color, top);
	if (n == 0)
		return 0.0;
	const double weight[3] = {0.5, 0.3, 0.2};
	double sumWeight = 0.0;
	double danger = 0.0;
	for (int i = 0; i < n; ++i)
	{
		sumWeight += weight[i];
		danger += weight[i] * (captureDiceCount(board, top[i].pos, !color) / 6.0);
	}
	return danger / sumWeight;
}

inline double dangerScore(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	double own = dangerOf(board, color);
	double enemy = dangerOf(board, !color);
	return 0.5 + 0.5 * (enemy - own);
} //占15%

inline double evaluate(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	int ownCount = countPieces(board, color);
	int enemyCount = countPieces(board, !color);
	if (ownCount == 0)
		return 0.0;
	if (enemyCount == 0)
		return 1.0;

	double own = weightedDistance(board, color, moveProbabilities(board, color));
	double enemy = weightedDistance(board, !color, moveProbabilities(board, !color));
	double distanceScore = 0.5 + (enemy - own) / (2.0 * (BOARD_SIZE - 1));

	double winChance = winningDice(board, color) / 6.0;
	double count = countScore(board, color);
	double danger = dangerScore(board, color);

	double base = BOT3_W_DIST * distanceScore + BOT3_W_COUNT * count + BOT3_W_DANGER * danger;
	base = std::max(0.0, std::min(1.0, base));
	double value = winChance + (1.0 - winChance) * base;
	return std::max(0.0, std::min(1.0, value));
}

// 所有分数都从我方视角算。对手掷完骰子后，会选择让这个分数最低的回应。
inline double afterEnemyReply(const int board[BOARD_SIZE][BOARD_SIZE], bool ownColor)
{
	bool enemyColor = !ownColor;
	int lastOwn = lastEnemyPiece(board, enemyColor);
	std::array<double, 7> replyScore;
	replyScore.fill(1.0);
	for (int number = 1; number <= 6; ++number)
	{
		int piece = enemyColor ? number : -number;
		position from = findpos(board, piece);
		if (from.x == 0 && from.y == 0)
			continue;
		for (position to : findmoves(piece, board, enemyColor))
		{
			if (winsAt(board, to, enemyColor, lastOwn))
			{
				replyScore[number] = 0;
				break;
			}
			int next[BOARD_SIZE][BOARD_SIZE];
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
} //评分发生在双方走完以后

} // namespace bot3_detail

inline Move botmove3_stanard(std::vector<int> candidate, const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	int lastEnemy = bot3_detail::lastEnemyPiece(board, color);
	Move bestMove{};
	double bestScore = -1.0;

	for (int number : candidate)
	{
		int piece = color ? number : -number;
		position from = findpos(board, piece);
		for (position to : findmoves(piece, board, color)) // 枚举所有合法移动
		{
			if (bot3_detail::winsAt(board, to, color, lastEnemy)) // 能直接赢就直接走
				return {from, to};

			int next[BOARD_SIZE][BOARD_SIZE];
			bot3_detail::tryMove(board, {from, to}, next);
			double score = bot3_detail::afterEnemyReply(next, color);

			if (score > bestScore)
			{
				bestScore = score;
				bestMove = {from, to};
			}
		}
	}
	return bestMove;
}
