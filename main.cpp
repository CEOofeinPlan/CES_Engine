#include "Engine.hpp"

using namespace CES;
using namespace Shapes;

int main() {
    Cell pt1(20, 20, 1, Color(0, 255, 255), Color(255, 0, 0), U'1');

    Screen sys;
    Input input;
    
    int x = 20, y = 20;
    bool running = true;

    while (running) {
        input.poll();

        if (input.justPressed(ESCAPE)) running = false;
        if (input.justPressed(SPACE)) sys.writeText(2, 2, 50, Color(255, 220, 0), Color(0, 0, 0), {U'J', U'U', U'M', U'P'});

        if (input.isDown(ARROW_LEFT)  || input.isDown(A)) --x;
        if (input.isDown(ARROW_RIGHT) || input.isDown(D)) ++x;
        if (input.isDown(ARROW_UP)    || input.isDown(W)) --y;
        if (input.isDown(ARROW_DOWN)  || input.isDown(S)) ++y;

        sys.writeCell(x, y, 10, Color(0, 255, 255), Color(0, 0, 0), U'@');
        sys.OutputCurWindow();

        this_thread::sleep_for(chrono::milliseconds(16));
    }

    return 0;
}