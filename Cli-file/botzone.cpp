#include <iostream>
#include <string>
#include "jsoncpp/json.h"
#include "bots/bot.h"

int main()
{
	std::string line;
	std::getline(std::cin, line);

	Json::Value input, output;
	Json::Reader reader;
	if (!reader.parse(line, input))
		return 1;

	int turn = input["responses"].size();
	const Json::Value &request = input["requests"][turn];

	if (request["phase"].asString() == "layout")
	{
		output["response"]["code"] = 0; // 初始排列 1,2,3,4,5,6
	}
	else
	{
		int board[size][size];
		for (int row = 0; row < size; ++row)
			for (int col = 0; col < size; ++col)
				board[row][col] = request["board"][row][col].asInt();

		bool isRed = request["color"].asInt() == 0;
		int dice = request["dice"].asInt();

		auto candidates = findcandidates(dice, board, isRed);
		Move m = botmove(candidates, board, isRed);

		output["response"]["x0"] = m.from.x - 1;
		output["response"]["y0"] = m.from.y - 1;
		output["response"]["x1"] = m.to.x - 1;
		output["response"]["y1"] = m.to.y - 1;
	}

	Json::FastWriter writer;
	std::cout << writer.write(output);
}
/*
和botzone交互的json内容
*/