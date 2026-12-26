#pragma once
#include <random>
#include "../game.h"
//纯随机版本
inline Move botmove1_random(std::vector<int> candidate, const int board[BOARD_SIZE][BOARD_SIZE], bool color)
{
	int last = candidate.size() - 1;
	std::mt19937 rng{std::random_device{}()};
	std::uniform_int_distribution<int> pick(0, last); //随机基础

	int piece = candidate[pick(rng)];
	piece = color ? piece : -piece; //解决candidate的正数问题

	std::vector<position> moves = findmoves(piece, board, color);
	std::uniform_int_distribution<int> pickMove(0, moves.size() - 1);
	position to = moves[pickMove(rng)];

	position from = findpos(board, piece);

	return {from, to};
}