#pragma once
#include "bot3_stanard.h"
#include <cmath>
#include <chrono>
#include <cstdint>
#include <unordered_map>

namespace bot4_detail
{
struct Features
{
	int frontDistance = BOARD_SIZE;
	int pieceCount = 0;
	int winDice = 0;
	int advanceDice = 0;
	int captureFrontDice = 0;
};

inline Features measure(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	using bot3_detail::distanceToGoal;
	Features f;
	int enemyDistance = BOARD_SIZE;
	for (int r = 1; r <= BOARD_SIZE; ++r)
		for (int c = 1; c <= BOARD_SIZE; ++c)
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
inline double evaluate(const int board[BOARD_SIZE][BOARD_SIZE], bool color)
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
inline double averageBestMove(const int board[BOARD_SIZE][BOARD_SIZE], bool color, const Reply &reply)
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
			int next[BOARD_SIZE][BOARD_SIZE];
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
// 首层骰点已知，只枚举候选棋。各版本共用走法与胜负判定。
template <class Reply>
inline Move chooseMove(const std::vector<int> &candidate, const int board[BOARD_SIZE][BOARD_SIZE],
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
			int next[BOARD_SIZE][BOARD_SIZE];
			bot3_detail::tryMove(board, {from, to}, next);
			// 下一层是对手回合，把分数换回本方视角。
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

// 五层包括当前这一步，之后双方交替再走四步。
inline constexpr int normalDepth = 5;
static_assert(normalDepth >= 1 && normalDepth <= 8); // 缓存键用 3 位记录剩余层数

enum class SearchMode { Fixed, Endgame };

inline int pieceCount(const int board[][BOARD_SIZE])
{
	int total = 0;
	for (int row = 0; row < BOARD_SIZE; ++row)
		for (int col = 0; col < BOARD_SIZE; ++col)
			total += board[row][col] != 0;
	return total;
}

class Search
{
	using Clock = std::chrono::steady_clock;
	using Cache = std::unordered_map<std::uint64_t, double>;
	SearchMode mode;
	const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(550);
	Cache depthCache;
	Cache endgameCache;

	// 各编号固定占 5 位。零表示已被吃，1～25 表示棋盘位置。
	static std::uint64_t makeKey(const int board[][BOARD_SIZE], bool red)
	{
		std::uint64_t key = std::uint64_t(red) << 60;
		for (int row = 0; row < BOARD_SIZE; ++row)
			for (int col = 0; col < BOARD_SIZE; ++col)
			{
				int piece = board[row][col];
				if (piece == 0)
					continue;
				int slot = piece > 0 ? piece - 1 : 6 + (-piece - 1);
				key |= std::uint64_t(row * BOARD_SIZE + col + 1) << (5 * slot);
			}
		return key;
	}

	// movesLeft 为 -1 时，一直搜到胜负确定。
	double beforeRoll(const int board[][BOARD_SIZE], bool color, int movesLeft)
	{
		if (mode != SearchMode::Fixed && movesLeft >= 0 && pieceCount(board) <= 4)
			movesLeft = -1;
		const bool exact = movesLeft == -1;
		Cache &cache = exact ? endgameCache : depthCache;
		auto key = makeKey(board, color);
		if (!exact)
			key |= std::uint64_t(movesLeft) << 61;
		auto found = cache.find(key);
		if (found != cache.end())
			return found->second;
		if (exact && (Clock::now() >= deadline || cache.size() >= 500000))
			throw BudgetReached{};

		double value;
		if (movesLeft == 0)
			value = evaluate(board, color);
		else
			value = averageBestMove(board, color, [&](const int next[][BOARD_SIZE], bool side)
			{
				return beforeRoll(next, side, exact ? -1 : movesLeft - 1);
			});

		if (exact || cache.size() < 250000)
			cache.emplace(key, value);
		return value;
	}

public:
	struct BudgetReached {};
	explicit Search(SearchMode searchMode) : mode(searchMode) {}

	Move bestMove(const std::vector<int> &candidate, const int board[][BOARD_SIZE], bool color)
	{
		return chooseMove(candidate, board, color, [&](const int next[][BOARD_SIZE], bool side)
		{
			return beforeRoll(next, side, normalDepth - 1);
		});
	}
};
} // namespace bot4_detail

// Bot4 默认搜索五层。搜索中棋子总数降至四枚或更少时，尝试算到终局。
inline Move botmove4_advanced(const std::vector<int> &candidate, const int board[][BOARD_SIZE], bool color)
{
	using bot4_detail::Search;
	using bot4_detail::SearchMode;
	try
	{
		return Search(SearchMode::Endgame).bestMove(candidate, board, color);
	}
	catch (const Search::BudgetReached &)
	{
		// 时间或缓存不足时，关闭残局求解，重新按固定五层搜索。
		return Search(SearchMode::Fixed).bestMove(candidate, board, color);
	}
}
