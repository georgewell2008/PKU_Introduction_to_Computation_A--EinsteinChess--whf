#pragma once
#include <ftxui/dom/elements.hpp>

struct BoardLayout
{
	bool compact;// 是否用紧凑布局
	int width;// 每个棋格的宽度
	int height;
};

//根据终端大小决定画多大
inline BoardLayout boardLayout(int columns, int rows)
{
	if (columns < 74 || rows < 23)
		return {true, 5, 1};
	return {false, 7, 3};
}

// A fixed illustration: R5 can win by moving to the bottom-right corner.
inline ftxui::Element homeBoard(BoardLayout layout)
{
	using namespace ftxui;
	const char *pieces[5][5] = {
	    {"", "", "", "", ""},
	    {"", "B2", "", "", ""},
	    {"", "", "", "B4", ""},
	    {"R1", "", "", "R5", ""},
	    {"", "", "", "", "↘"}};
	Elements rows;
	for (int r = 0; r < 5; ++r)
	{
		Elements line;
		for (int c = 0; c < 5; ++c)
		{
			auto bg = (r + c) % 2 ? Color::RGB(128, 101, 78) : Color::RGB(170, 169, 167);
			auto ink = Color::RGB(0, 0, 0);
			if (r == 3 && c == 0)
				ink = Color::White;
			if (r == 3 && c == 3)
				bg = Color::RGB(191, 144, 8);
			if (r == 4 && c == 4)
			{
				bg = Color::RGB(81, 81, 81);
				ink = Color::RGB(224, 183, 85);
			}
			line.push_back(text(pieces[r][c]) | bold | center |
			               ftxui::size(WIDTH, EQUAL, layout.width) |
			               ftxui::size(HEIGHT, EQUAL, layout.height) |
			               color(ink) | bgcolor(bg));
		}
		rows.push_back(hbox(line));
	}
	return vbox({vbox(rows), text(""), text("E I N S T E I N") | bold | hcenter});
}
//这就是用来画开始菜单的 2026.12.20 13:50