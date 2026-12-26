// TUI（终端图形界面）入口：本文件负责显示页面、接收按键。
// 棋局规则和回合推进交给 match.h 中的 Match，存档操作交给 storage.h。
#include "match.h"
#include <cctype>
#include <string_view>
#include "home_board.h"
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>

using namespace ftxui;
using std::string;
// 当前页面。新游戏流程：Home → Mode → Side（选颜色）→ Opponent（选对手）→ Board。
enum class Page
{
	Home,
	Mode,
	Side,
	Opponent,
	Board,
	Save,
	Load,
	ReplayList,
	ReplayBoard,
	Help
};

// Element 是一个可显示的界面元素；Elements 是多个元素的集合。
// 用 3×3 的点阵画骰子：奇数有中心点，2/4/6 再逐步添加两侧的点。
Element diceFace(int n) //Element 表示一个界面元素，Elements 是装着多个 Element 的 vector
{
	Elements photo_dice;
	for (int r = 0; r < 3; r++)
	{
		string line;
		for (int c = 0; c < 3; c++)
		{
			bool dot = (r == 1 && c == 1 && n % 2) || (n >= 2 && r == c && r != 1) || (n >= 4 && r + c == 2 && r != 1) || (n == 6 && r == 1 && c != 1);
			line += dot ? "● " : "  ";
		}
		photo_dice.push_back(text(line)); //text() 是 FTXUI 提供的函数。传给它一个字符串，它会返回一个 Element
	}
	return vbox(photo_dice); // vbox() 是 FTXUI 提供的函数。v 是 vertical（竖直）的缩写。它把多个界面元素从上到下排列，返回一个 Element
}

//App 负责记录界面状态、处理按键和绘制界面
struct App
{
	Replay replay; // 复盘有独立的棋盘和步数，不会改动正在下的棋。
	Match match;                               // 保存棋局。
	Page page = Page::Home, back = Page::Home; // page 是当前页，back 是关闭保存、读取或帮助页后的返回页。
	string notice, name;                       // notice 显示操作提示，name 是正在输入的存档名。
	std::vector<string> files;                 // 保存可读取的存档名。
	// 三种菜单各自记录选中项，避免切换页面时互相影响。
	int selected_file = 0;
	int selected_home = 0;
	static constexpr std::string_view homeKeys = "ncslr?q";
	static constexpr int menuCount = homeKeys.size();
	bool twoPlayers = false;
	bool newGameRed = true;
	int selected_opponent = 1;
	static constexpr BotLevel opponents[] = {BotLevel::Random, BotLevel::Bot3, BotLevel::Bot5}; // 菜单下标 0/1/2 对应简单、普通、困难三个对手。 所有 App 共用这份对手列表，运行时不能修改。
	bool exit = false;

	// 绘制主菜单。const 表示绘图过程不修改 App 的状态。
	// FTXUI 用于附加颜色、尺寸等样式。
	Element home() const
	{
		const auto term = Terminal::Size();                    //调用 FTXUI 的 Terminal 类提供的 Size() 函数，返回窗口尺寸
		const auto layout = boardLayout(term.dimx, term.dimy); // 根据终端宽高选择紧凑布局，避免小窗口放不下菜单和装饰棋盘。
		const int menuWidth = layout.compact ? 20 : 28;        //旁边那列菜单选项的宽度
		const auto gold = Color::RGB(224, 183, 85);
		const string names[] = {"New game", "Continue", "Save game", "Load game", "Replay", "Help", "Quit"};
		Elements items; //用来装主菜单的 7 行选项
		for (int i = 0; i < menuCount; ++i)
		{
			const bool selected = (i == selected_home);
			const bool inactive = (i == 1 || i == 2) && !match.active; // 没有正在进行的棋局时，将 Continue 和 Save game 显示为灰色。
			const auto black = Color::RGB(0, 0, 0);
			const auto grey = Color::RGB(137, 137, 137);
			auto ink = inactive ? grey : Color::RGB(234, 234, 230);               //这行菜单没被选中时的文字颜色
			auto paper = i % 2 ? Color::RGB(14, 14, 14) : Color::RGB(23, 23, 23); //这一行菜单没被选中时的背景色，奇偶不同色
			string shortcut(1, std::toupper(homeKeys[i]));
			auto key = text(" " + shortcut + " ") | bold |
			           color(selected ? gold : ink) | bgcolor(selected ? black : Color::RGB(48, 48, 48));
			auto marker = text(selected ? " ▶ " : "   ");
			auto row = hbox({marker, text(names[i]) | bold, filler(), key, text("  ")});
			auto item = row | vcenter | ftxui::size(WIDTH, EQUAL, menuWidth) |
			            ftxui::size(HEIGHT, EQUAL, layout.compact || term.dimy < 23 ? 1 : 3) |
			            color(selected ? black : ink) | bgcolor(selected ? gold : paper);
			items.push_back(item);
		}
		auto menu = vbox(items);
		if (term.dimx < 56)
		{
			if (term.dimy < 16)
				return vbox({text("E I N S T E I N") | hcenter, text(""), menu});
			return vbox({homeBoard(layout) | hcenter, text(""), menu | hcenter});
		}
		return hbox({homeBoard(layout) | vcenter, text("      "), menu | vcenter});
	}
	Element sideChoice(bool red, bool compact) const
	{
		const auto accent = red ? Color::RGB(255, 112, 102) : Color::RGB(104, 175, 255);
		const bool selected = red == newGameRed;
		const auto ink = selected ? Color::RGB(0, 0, 0) : Color::Grey70;
		const auto paper = selected ? Color::RGB(224, 183, 85) : Color::RGB(48, 48, 48);
		auto key = text(red ? " R " : " B ") | bold;
		auto name = text(red ? " Red" : " Blue") | bold;
		auto turn = text(red ? "First " : "Second ");
		auto marker = text(selected ? " ▶ " : "   ") | bold;
		auto bar = hbox({marker, key, name, filler(), turn}) | color(ink) | bgcolor(paper);
		bar = bar | ftxui::size(WIDTH, EQUAL, 20);
		if (compact)
			return bar;

		Elements rows;
		for (int row = 0; row < 5; row++)
		{
			Elements cells;
			for (int col = 0; col < 5; col++)
			{
				bool start = red ? row + col <= 2 : row + col >= 6; // 双方各占一个角的 6 格
				bool goal = red ? row + col == 8 : row + col == 0;
				auto bg = (row + col) % 2 ? Color::RGB(35, 35, 37) : Color::RGB(52, 52, 55);
				string mark = start ? "●" : "";
				if (goal)
					mark = red ? "↘" : "↖";
				cells.push_back(text(mark) | bold | hcenter | ftxui::size(WIDTH, EQUAL, 4) |
				                color(goal ? Color::RGB(224, 183, 85) : accent) | bgcolor(bg));
			}
			rows.push_back(hbox(cells));
		}
		return vbox({vbox(rows), text(""), bar});
	}
	// 绘制对局页：棋盘、骰子、最近几步记录，以及当前操作提示。
	Element board() const
	{
		// 共用棋盘绘图。第 0 步还没有走法，之后显示刚走过的起点和终点。
		const bool watching = page == Page::ReplayBoard;
		const auto &g = watching ? replay.frames[replay.index].game : match.game;
		auto term = Terminal::Size();
		const auto layout = boardLayout(term.dimx, term.dimy);
		const auto compact = layout.compact;
		const auto width = layout.width;
		const auto height = layout.height;
		Elements board_rows;
		auto legal = !watching && g.piece && !match.finished ? match.moves() : std::vector<position>{}; // 已选中棋子时，取得它可以走到的位置，用于高亮；否则使用空列表。
		for (int row = 1; row <= 5; row++)
		{
			Elements line{text(std::to_string(row) + " ") | vcenter};
			for (int col = 1; col <= 5; col++)
			{
				position p{row, col};              // position 的 x 是行、y 是列，取值 1～5；数组下标需要减 1。
				int n = g.board[row - 1][col - 1]; // 棋盘中的正数是红方，负数是蓝方，0 表示空格。
				string s = label(n);               //把数字变成棋子
				Color bg = (row + col) % 2 ? Color::RGB(128, 101, 78) : Color::RGB(170, 169, 167);
				bool destination = !watching && legal.empty() && same(p, match.last);
				if (watching && replay.index > 0)
				{
					const Move &step = replay.frames[replay.index].move;
					destination = same(p, step.from) || same(p, step.to);
				}
				for (int i = 0; i < legal.size(); i++)
				{
					if (same(legal[i], p))
						destination = true;
				}
				if (destination)
					bg = watching && n < 0 ? Color::RGB(148, 148, 148) : Color::RGB(91, 91, 91); // 用灰色标记目标格。
				bool selected = !watching && !match.finished && ((g.piece && n == g.piece) || (g.setup && same(p, match.cursor)));
				if (selected)
					bg = Color::RGB(191, 144, 8); // 用金色标记选中的棋子或正在布阵的格子。
				if (destination && n == 0)
					s = "·";
				if (!watching && !match.finished && same(p, match.cursor))
					s = "[" + s + "]"; // 用方括号表示键盘光标。
				Color piece_color = (n > 0 || destination) && !selected ? Color::White : Color::Black;
				if (n < 0)
					piece_color = Color::RGB(0, 0, 0);
				line.push_back(text(s) | bold | center | ftxui::size(WIDTH, EQUAL, width) | ftxui::size(HEIGHT, EQUAL, height) | color(piece_color) | bgcolor(bg));
			}
			board_rows.push_back(hbox(line));
		}
		Elements cols{text("  ")};
		for (int c = 1; c <= 5; c++)
			cols.push_back(text(std::to_string(c)) | center | ftxui::size(WIDTH, EQUAL, width));
		board_rows.push_back(hbox(cols));
		string opponent = botName(g.level);
		string players = g.usercolor ? "Red: You     Blue: " + opponent : "Red: " + opponent + "     Blue: You";
		if (g.pvp)
			players = "Red: Player 1    Blue: Player 2";
		board_rows.insert(board_rows.begin(), text(players));
		if (watching)
			return replayPanel(vbox(board_rows), layout, term.dimx);
		// 按“结束、布阵、已选棋子、等待选棋子”的状态生成提示。
		string hint; //右下格子
		if (match.finished)
			hint = match.message; // Red/Blue wins!
		else if (g.setup)
		{
			hint = "Place at " + coord(match.cursor) + ":";
			for (int i = 1; i <= 6; i++)
				if (match.available(i))
					hint += " " + std::to_string(i);
		}
		else if (g.piece) // 已经选中棋子，正在选择落点
			hint = label(g.piece) + " > " + coord(match.cursor);
		else //选子
		{
			hint = "Select";
			for (int i : match.candidates())
				hint += " " + label(match.whosturn() ? i : -i);
		}
		Elements log;                //历史记录
		int count = compact ? 2 : 6; // 小窗口只显示最近 2 步，大窗口显示最近 6 步。
		for (int i = std::max(0, int(match.history.size()) - count); i < int(match.history.size()); i++)
			log.push_back(text(match.history[i]));
		if (log.empty())
			log.push_back(text("No moves recorded"));
		auto roll = text(g.setup ? "Setup" : ("Roll " + std::to_string(g.dice) + "   Round " + std::to_string(g.round / 2 + 1))); //右上角的格子
		if (!compact && !g.setup)
			roll = hbox({diceFace(g.dice), text("  "), roll | vcenter});
		string title = match.whosturn() ? " Red to move " : " Blue to move "; //右下角格子
		if (g.setup)
			title = g.setupRed() ? " Red setup " : " Blue setup ";
		if (match.finished)
			title = " Result ";
		auto info = vbox({window(text(" Dice "), roll),
		                  window(text(" History "), vbox(log)), window(text(title), text(hint))});
		auto body = term.dimx < 70 ? vbox({vbox(board_rows), info}) : hbox({vbox(board_rows) | vcenter, text("    "), info | vcenter}); // 窄窗口上下排列棋盘和信息，宽窗口左右排列。
		string keys = g.setup ? "1-6: place   0: random   Esc: menu   S: save" : "Arrows / Enter   Esc: menu   S: save";
		string status = match.finished ? "" : match.message;
		if (match.recorder.failed)
			status += " Replay recording failed.";
		return vbox({body, text(match.finished ? "Enter: home" : keys), text(status)});
	}

	// 复盘只显示当前步及之前的记录，退回时同时更新骰点、棋谱和胜负提示。
	Element replayPanel(Element grid, BoardLayout layout, int columns) const
	{
		int i = replay.index;
		const auto &frame = replay.frames[i];
		string progress = "Step " + std::to_string(i) + " / " + std::to_string(replay.frames.size() - 1);
		auto roll = text("Starting position");
		string result = frame.game.redTurn() ? "Red to move" : "Blue to move";
		if (i > 0)
		{
			roll = text("Roll " + std::to_string(frame.game.dice));
			if (!layout.compact)
				roll = hbox({diceFace(frame.game.dice), text("  "), roll | vcenter});
			// 这一帧已经走完，所以总步数为奇数时，刚走的是红方。
			string side = frame.game.redTurn() ? "Blue" : "Red";
			result = side + (frame.won ? " wins!" : " moved");
		}
		Elements log;
		int count = layout.compact ? 2 : 6;
		for (int j = std::max(1, i - count + 1); j <= i; ++j)
		{
			auto row = text(replay.frames[j].description);
			if (j == i)
				row = row | bold | color(Color::RGB(224, 183, 85));
			log.push_back(row);
		}
		if (log.empty())
			log.push_back(text("No moves yet"));
		auto info = vbox({window(text(" Replay "), roll), window(text(" History "), vbox(log)),
		                  window(text(" " + progress + " "), text(result))});
		auto body = columns < 70 ? vbox({grid, info}) : hbox({grid | vcenter, text("    "), info | vcenter});
		return vbox({body, text("← Previous   → Next   Esc: list")});
	}
	Element loadMenu() const
	{
		bool replays = page == Page::ReplayList;
		const auto term = Terminal::Size();
		const auto gold = Color::RGB(224, 183, 85);
		const int width = std::min(44, term.dimx);
		const int total = int(files.size());
		const int visible = std::min(9, std::max(1, term.dimy - 5));
		int first = std::max(0, selected_file - visible / 2);
		first = std::min(first, std::max(0, total - visible)); // 到达末尾时，向前补足可显示的行数。

		string count = total == 0 ? "0" : std::to_string(selected_file + 1) + " / " + std::to_string(total);
		auto title = hbox({text(replays ? " Replay" : " Load game") | bold, filler(), text(count + " ")}) | color(gold);
		Elements list{title, text("")};
		if (files.empty())
			list.push_back(text(replays ? "No replays available." : "No saves available.") | hcenter | color(Color::Grey70));
		for (int i = first; i < total && i < first + visible; i++)
		{
			bool selected = i == selected_file;
			auto paper = i % 2 ? Color::RGB(22, 22, 22) : Color::RGB(36, 36, 36);
			auto row = hbox({text(selected ? " ▶ " : "   "), text(files[i]) | flex, text(" ")});
			if (selected)
				row = row | bold | color(Color::Black) | bgcolor(gold);
			else
				row = row | color(Color::Grey70) | bgcolor(paper);
			list.push_back(row);
		}
		list.push_back(text(""));
		string keys = width < 34 ? "↑↓  Enter: load  Esc: back" : "↑ ↓  Select   Enter: load   Esc: back";
		if (replays)
			keys = width < 40 ? "↑↓  Enter: watch  Esc: back" : "↑ ↓  Select   Enter: watch   Esc: back";
		if (files.empty())
			keys = "Esc: back";
		list.push_back(text(keys) | hcenter | color(Color::Grey70));
		return vbox(list) | ftxui::size(WIDTH, EQUAL, width);
	}
	// 页面分发：只绘制当前 page，再统一添加提示文字、居中和背景色。
	Element render() const
	{
		Element body;
		switch (page)
		{
		case Page::Home:
			body = home();
			break;
		case Page::ReplayBoard:
		case Page::Board:
			body = board();
			break;
		case Page::Mode:
		{
			Elements rows{text("Choose game mode") | bold | hcenter, text("")};
			for (int i = 0; i < 2; ++i)
			{
				auto row = text(i ? "  [2]  Two players (local)  " : "  [1]  Play against a bot   ") | bold;
				if (i == twoPlayers)
					row = row | bgcolor(Color::RGB(224, 183, 85)) | color(Color::Black);
				rows.push_back(row);
			}
			rows.push_back(text(""));
			rows.push_back(text("Up / Down   Enter: play   Esc: back"));
			body = vbox(rows);
			break;
		}
		case Page::Side:
		{
			const auto term = Terminal::Size();
			const bool compact = term.dimx < 44 || term.dimy < 13;
			auto red = sideChoice(true, compact);
			auto blue = sideChoice(false, compact);
			auto choices = compact ? vbox({red, text(""), blue}) : hbox({red, text("    "), blue});
			auto keys = text(compact ? "↑ ↓  Enter  Esc" : "← →  Choose    Enter: confirm    Esc: back");
			body = vbox({text("Choose your side") | bold | color(Color::RGB(224, 183, 85)) | hcenter,
			             text(""), choices, text(""), keys | color(Color::Grey70) | hcenter});
			break;
		}
		case Page::Opponent:
		{
			Elements choices{text("Choose your opponent") | bold, text("")};
			const char *difficulty[] = {"Easy", "Normal", "Hard"};
			for (int i = 0; i < 3; ++i)
			{
				auto row = hbox({text("  [" + std::to_string(i + 1) + "]  "), text(botName(opponents[i])),
				                 filler(), text(difficulty[i]), text("  ")}) |
				           ftxui::size(WIDTH, EQUAL, 32);
				if (i == selected_opponent)
					row = row | bgcolor(Color::RGB(224, 183, 85)) | color(Color::RGB(0, 0, 0));
				choices.push_back(row);
			}
			choices.push_back(text(""));
			choices.push_back(text("Up / Down   Enter: play   Esc: back"));
			body = vbox(choices);
			break;
		}
		case Page::Help:
			body = vbox({text("HOW TO PLAY"), text("R: replay   Up/Down: select   Enter: watch   Left/Right: step"), text("N then 2: local game. Red sets up first. 0: random setup."), text("Red moves right or down. Blue moves left or up."), text("A diagonal step is also legal. Landing captures either side."),
			             text("Reach the far corner or capture every enemy piece."), text("Roll: use the matching number or the nearest on either side."),
			             text("Arrows: move cursor   Enter: confirm   Backspace: reselect"), text("S: save   Esc: menu   C: continue   Esc: close help")});
			break;
		case Page::Save:
			body = vbox({text("Save game"), text("Name: " + name + "_"), text("Enter: save (overwrites same name)   Esc: cancel")});
			break;
		case Page::ReplayList:
		case Page::Load:
			body = loadMenu();
			break;
		}
		return vbox({body, text(notice) | color(Color::Yellow)}) | center | flex | color(Color::White) | bgcolor(Color::RGB(0, 0, 0));
	}
	// 打开临时页面前记住原页面，按 Esc 时可以返回。
	// 用来打开保存、读档、帮助这类临时页面
	void dialog(Page next)
	{
		back = page;
		page = next;
		notice.clear();
	}
	// 存档和复盘共用列表，文件放在不同目录中。
	void openLoad(bool replays = false)
	{
		dialog(replays ? Page::ReplayList : Page::Load);
		files.clear();
		selected_file = 0;
		std::error_code ec;
		string directory = replays ? "replays" : "saves";
		fs::create_directories(directory, ec);
		if (ec)
		{
			notice = "Cannot open " + directory + " directory.";
			return;
		}
		for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))//遍历文件夹
		{
			auto &p = it->path();//取出当前这一项的路径，p 就是这条路径的别名
			if (fs::is_regular_file(it->symlink_status(ec)) && p.extension() == ".txt")
				files.push_back(p.stem().u8string());
		}
		if (ec)
			notice = "Cannot list all " + directory + ".";//如果扫描途中出错，程序会提示没能列出全部存档
		std::sort(files.begin(), files.end());
		if (replays)
			std::reverse(files.begin(), files.end()); // 时间格式从年写到秒，倒序时最近的对局排在前面。
	}
	// 只有存在活动棋局时才允许打开保存页。
	void openSave()
	{
		if (!match.active)
		{
			notice = "No active game.";//无棋局保存
			return;
		}
		name.clear();// 清空上次输入的存档名
		dialog(Page::Save);
	}
	// 统一处理输入。每个页面处理完就 return，避免同一按键触发其他页面的动作。
	void key(Event e)
	{
		auto k = e.is_character() ? e.character() : string{}; // 字母、数字等字符放进 k；方向键、回车等特殊键直接比较 Event。
		// Esc 优先处理：对局回菜单，选对手回选颜色，临时页面回 back。
		if (e == Event::Escape)
		{
			notice.clear();
			if (page == Page::ReplayBoard)
				page = Page::ReplayList;
			else if (page == Page::Board || page == Page::Mode)
				page = Page::Home;
			else if (page == Page::Side)
				page = Page::Mode;
			else if (page == Page::Opponent)
				page = Page::Side;
			else if (page != Page::Home)
				page = back;
			return;// home页按esc留在菜单
		}
		// 保存页先处理文字输入，保留文件名中的大小写。回车时校验并写入存档。
		if (page == Page::Save)
		{
			if (e == Event::Return)
			{
				if (!validSaveName(name))
				{
					notice = "Enter a valid filename.";
					return;
				}
				if (!writeSave(name, serialize(match.game)))
				{
					notice = "Save failed. Retry or press Esc.";
					return;
				}
				page = Page::Home;
				notice = "Saved " + name + ".";
			}
			else if (e == Event::Backspace && !name.empty())
				name.pop_back();
			else if (k.size() == 1 && k[0] >= 32 && k[0] < 127 && name.size() < 80)
				name += k;// 不能输入中文名
			return;
		}
		if (k.size() == 1 && k[0] >= 'A' && k[0] <= 'Z')
			k[0] += 'a' - 'A'; // 其他页面将字母统一为小写，使快捷键不区分大小写。
		// 回放只改变下标。单独处理并返回，避免按键传给正在进行的棋局。
		if (page == Page::ReplayBoard)
		{
			if (e == Event::ArrowRight && replay.index + 1 < int(replay.frames.size()))
				++replay.index;
			if (e == Event::ArrowLeft && replay.index > 0)
				--replay.index;
			return;
		}
		if (page == Page::Load || page == Page::ReplayList)
		{
			if (files.empty())
				return;
			notice.clear();
			if (e == Event::ArrowDown)
				selected_file = std::min(selected_file + 1, int(files.size()) - 1);
			if (e == Event::ArrowUp)
				selected_file = std::max(0, selected_file - 1);
			if (e == Event::Return)
			{
				if (page == Page::ReplayList)
				{
					notice = replay.loadreplay(files[selected_file]);
					if (notice.empty())
						page = Page::ReplayBoard;
					return;
				}
				std::ifstream in(fs::u8path("saves/" + files[selected_file] + ".txt"));
				// 先读入临时棋局，只有解析成功才替换当前对局，防止坏存档破坏状态。
				GameState temp;
				notice = parseSave(in, temp);
				if (notice.empty())//空白代表成功
				{
					match.restore(temp);
					page = Page::Board;
				}
			}
			return;
		}
		if (page == Page::Help)
			return;
		if (k == "?")
		{
			dialog(Page::Help);
			return;
		}
		if (page == Page::Home)
		{
			notice.clear();
			if (e == Event::ArrowUp)
				selected_home = (selected_home + menuCount - 1) % menuCount; // 向上越过第一项时回到最后一项。
			if (e == Event::ArrowDown)
				selected_home = (selected_home + 1) % menuCount;
			if (e == Event::Return)
			{
				k = string(1, homeKeys[selected_home]); // 将回车选菜单转换为对应快捷键，复用下面同一套处理逻辑。
				if (k == "?")
				{
					dialog(Page::Help);
					return;
				}
			}
			if (k == "q")
				exit = true;
			if (k == "n")
			{
				twoPlayers = false;
				page = Page::Mode;
			}
			if (k == "c")
			{
				if (match.active)
					page = Page::Board;
				else
					notice = "No active game.";
			}
			if (k == "s")
				openSave();
			if (k == "l")
				openLoad();
			if (k == "r")
				openLoad(true);
			return;
		}
		if (page == Page::Mode)
		{
			if (e == Event::ArrowUp || e == Event::ArrowDown)
				twoPlayers = !twoPlayers;
			if (e == Event::Return)
				k = twoPlayers ? "2" : "1";//1去选颜色 2去pvp
			if (k == "2")
			{
				GameState fresh;
				fresh.pvp = true;
				match.restore(fresh);
				page = Page::Board;
				return;
			}
			if (k != "1" && k != "r" && k != "b")
				return;
			page = Page::Side;
			if (k == "1")
				return;
		}
		if (page == Page::Side)
		{
			if (e == Event::ArrowLeft || e == Event::ArrowRight || e == Event::ArrowUp || e == Event::ArrowDown)
				newGameRed = !newGameRed; // 只有红蓝两项，按方向键就在两者之间切换。
			if (e == Event::Return)
				k = newGameRed ? "r" : "b"; // 回车确认当前选中的颜色。
			if (k == "r" || k == "b")
			{
				newGameRed = k == "r";
				selected_opponent = 1;
				page = Page::Opponent;
			}
			return;
		}
		if (page == Page::Opponent)
		{
			if (e == Event::ArrowUp)
				selected_opponent = (selected_opponent + 2) % 3;
			if (e == Event::ArrowDown)
				selected_opponent = (selected_opponent + 1) % 3;
			bool shortcut = k == "1" || k == "2" || k == "3";
			if (shortcut)
				selected_opponent = k[0] - '1';
			if (shortcut || e == Event::Return)
			{
				// 颜色和对手选好后，创建默认棋局；restore 也负责初始化布阵状态。
				GameState fresh;
				fresh.usercolor = newGameRed;
				fresh.level = opponents[selected_opponent];
				match.restore(fresh);
				page = Page::Board;
			}
			return;
		}
		// 前面的页面分支都已返回；以下处理对局页的输入。
		if (match.finished)
		{
			if (e == Event::Return)
				page = Page::Home;
			return;
		}
		if (k == "s")
		{
			openSave();
			return;
		}
		if (match.game.setup)
		{
			if (k == "0")
				match.randomSetup();
			else if (k.size() == 1 && k[0] >= '1' && k[0] <= '6')
				match.placepiece(k[0] - '0'); // 布阵时输入 1～6 放置棋子，落点及下一格由 Match 管理。
			return;
		}
		auto &p = match.cursor;
		bool arrow = e == Event::ArrowUp || e == Event::ArrowDown || e == Event::ArrowLeft || e == Event::ArrowRight;
		if (arrow)
		{
			std::vector<position> choices;
			if (match.game.piece)
				choices = match.moves(); // 已选棋子，只在合法落点之间切换。
			else
			{
				for (int number : match.candidates())
				{
					int piece = match.whosturn() ? number : -number;
					choices.push_back(findpos(match.game.board, piece));
				}
			}
			int count = int(choices.size());
			for (int i = 0; i < count; i++)
			{
				if (same(p, choices[i]))
				{
					if (e == Event::ArrowUp || e == Event::ArrowLeft)
						p = choices[(i + count - 1) % count];
					else
						p = choices[(i + 1) % count];
					break;
				}
			}
			return;
		}
		if (e == Event::Backspace)
		{
			if (match.game.piece)
				p = findpos(match.game.board, match.game.piece); // 取消后光标回到刚选的棋子。
			match.game.piece = 0; // 按退格取消选子。
			match.message.clear();
		}
		if (e == Event::Return)
			match.confirmEnter(); // 按回车由 Match 判断是选棋子还是确认落点，并推进回合。
	}
};
// 创建全屏终端界面，连接绘图和输入处理，最后进入事件循环。
int main()
{
	App app;
	auto screen = ScreenInteractive::Fullscreen();
	// [&] 让回调使用外面的 app 和 screen。Renderer 根据最新状态生成画面。
	auto ui = Renderer([&]
	                   { return app.render(); }) |
	          // 捕获事件后更新 App；return true 表示事件已处理，不再向内传递。
	          CatchEvent([&](Event e)
	                     {
		app.key(e);
		if(app.exit)screen.Exit();
		return true; });
	screen.Loop(ui); // 持续等待输入并刷新画面，直到退出菜单触发 screen.Exit()。
}
