#include "Engine.hpp"
#include <queue>
#include <random>

using namespace CES;
using namespace Shapes;
using namespace std;

vector<Cell> wrapeUpSnake(deque<pair<int, int>>& xy) {
    vector<Cell> res;
    int i = 0;
    for (auto& c : xy) {
        Cell tmp(c.first, c.second, -1, Color(255, 255, 255), Color(0,0,0), U' ');
        if (i == 0) tmp.Back_ARGB = Color(20, 83, 45);
        else if (i == xy.size()-1) tmp.Back_ARGB = Color(134, 239, 172);
        else tmp.Back_ARGB = Color(34, 197, 94);
        res.push_back(tmp);
        ++i;
    }

    return res;
}

int main() {
    random_device seed;
    mt19937 rng(seed());
    uniform_int_distribution X_rng(6, 84);
    uniform_int_distribution Y_rng(11, 39);
    int width = 80;
    int height = 30;
    int x = 40, y = 25;
    int apX = X_rng(rng), apY = Y_rng(rng);
    int score = 0;
    bool running = true;

    deque<pair<int, int>> snake;
    snake.push_back(make_pair(40, 25));
    snake.push_back(make_pair(40, 26));
    snake.push_back(make_pair(40, 27));
    snake.push_back(make_pair(40, 28));

    int dir = 0; // 0 = Oben, 1 = Rechts, 2 = Unten, 3 = Links

    Screen sys;
    Input input;

    Polygon border(0);
    unordered_set<Cell, Cell::Cell_Hash> edges;
    edges.insert(Cell(5, 10, 0, Color(255, 255, 255), Color(155, 155, 155)));
    edges.insert(Cell(85, 10, 0, Color(255, 255, 255), Color(155, 155, 155)));
    edges.insert(Cell(85, 40, 0, Color(255, 255, 255), Color(155, 155, 155)));
    edges.insert(Cell(5, 40, 0, Color(255, 255, 255), Color(155, 155, 155)));
    border.calculate_polygon(edges, U' ', Color(255, 255, 255), Color(155, 155, 155));

    int it = 0;
    int lastDir = dir;
    while (running) {
        input.poll();
        if (input.justPressed(ESCAPE)) running = false; // Beendigung des Programms
        if (input.justPressed(W) && lastDir != 2) dir = 0;
        else if (input.justPressed(D) && lastDir != 3) dir = 1;
        else if (input.justPressed(S) && lastDir != 0) dir = 2;
        else if (input.justPressed(A) && lastDir != 1) dir = 3;

        if (it >= 10 || (lastDir % 2 == 1 && it >= 5)) {
            switch (dir) {
                case 0: y--; break;
                case 1: x++; break;
                case 2: y++; break;
                case 3: x--; break;
            };

            if (apX == x && apY == y) {
                score++;
                sys.removeCell(Cell(apX, apY));
                apX = X_rng(rng);
                apY = Y_rng(rng);
                snake.push_front({apX, apY});
            }

            if (x < 6 || x > 84 || y < 11 || y > 39 || find(snake.begin()+1, snake.end(), snake.front()) != snake.end()) {
                sys.ClearConsole();
                while (1) {
                    sys.writeText(1, 1, 1, Color(255, 255, 255), Color(0,0,0), "Score: ");
                    sys.writeText(9, 1, 1, Color(255, 255, 255), Color(0,0,0), to_string(score));
                    sys.writeText(5, 10, 0, Color(255, 255, 255), Color(0,0,0), "GAME OVER!");
                    sys.OutputCurWindow();
                }
            }
            sys.removeCell(Cell(snake.back().first, snake.back().second));
            snake.pop_back();
            snake.push_front(make_pair(x,y));
            sys.writeCell(border.getPolygon());
            sys.writeCell(wrapeUpSnake(snake));
            sys.writeCell(Cell(apX, apY, 0, Color(0,0,0), Color(255, 0, 0), ' '));
            sys.writeText(1, 1, 1, Color(255, 255, 255), Color(0,0,0), "Score: ");
            sys.writeText(9, 1, 1, Color(255, 255, 255), Color(0,0,0), to_string(score));
            sys.OutputCurWindow();
            it = 0;
            lastDir = dir;
        } else it++;
        this_thread::sleep_for(chrono::milliseconds(16));
    }

    return 0;
}