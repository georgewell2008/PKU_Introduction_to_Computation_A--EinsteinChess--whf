#pragma once
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

inline std::vector<std::string> listsaves()
{
	std::vector<std::string> names = {};

	std::error_code ec;
	fs::create_directories("saves", ec); //没有saves就创建

	for (const auto &file : fs::directory_iterator("saves"))
	{
		if (file.is_regular_file() && file.path().extension() == ".txt")
		{
			names.push_back(file.path().stem().string());
		}
	}

	return names;
}

inline int Ask() //to ask whether to load saves
{
	std::vector<std::string> names = listsaves();
	if (names.empty())
	{
		std::cout << "              (No saves aviliable now.)\n";
	}
	std::string mode;
	while (true)
	{
		if (!std::getline(std::cin, mode))
		{
			return -1;
		}
		else
		{
			if (mode == "q")
			{
				return -1;
			}
			else if (mode == "n")
			{
				return 0;
			}
			else if (mode == "s" && !names.empty())
			{
				return 1;
			}
			else if (mode == "s" && names.empty())
			{
				std::cout << "No saves aviliable now. Enter n to start a new game.\n";
			}
			else
			{
				std::cout << "Illegal input.Try again:\n";
			}
		}
	}
}

inline std::string choosesave()
{
	std::vector<std::string> names = listsaves();
	std::cout << "Choose a save:\n";
	for (std::string s : names)
	{
		std::cout << s << '\n';
	}

	std::string name;
	while (std::getline(std::cin, name))
	{
		for (const std::string &s : names)
		{
			if (name == s)
			{
				return name;
			}
		}
		std::cout << "Save not found. Try again:\n";
	}

	return "";
}

inline std::vector<int> readsave(std::string name)
{
	std::vector<int> save;
	std::ifstream read("saves/" + name + ".txt");
	std::string type;
	read >> type;
	if (type == "save_in_choosemove")
	{
		save.push_back(-100);
		int x;
		while (read >> x)
		{
			save.push_back(x);
		}
		return save;
	}
	if (type == "save_in_choosepiece")
	{
		save.push_back(-200);
		int x;
		while (read >> x)
		{
			save.push_back(x);
		}
		return save;
	}
	if (type == "save_in_writeboard")
	{
		save.push_back(-300);
		int x;
		while (read >> x)
		{
			save.push_back(x);
		}
		return save;
	}
	return {};
}
/*
------------------------------------------------------------------------
2026.12.1 19:48
这个文件夹主管存档的阅读以及开头询问是否要以存档开始
#listsaves()的作用是在选择存档时列出目前所有可用的存档，供玩家选择
## Ask()函数询问进入游戏的方式
s -> save||n -> newgame
### choosesave()的作用是读取玩家想要的存档，为下面的读档做准备
#### readsave()是主要读档函数，包含：用开头字符串识别存档类型、读取棋盘信息并返回的作用
返回均以vector<int>形式。

值得注意的是，目前没有任何对错误存档的判定，也就是说损坏的存档可能无法正常读取。
------------------------------------------------------------------------
*/
