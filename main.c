// // // cd /home/student/Documents/CProgramming/CGame/
// // gcc main.c -lcurses -lm -o game && ./game
// // // gcc main.c -lcurses -lm
// // // ./a.out     <-- to run

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ncurses.h>
#include <unistd.h>  // for usleep()
#include <math.h>  // for roundf()

#define MIN(a, b) ((a) < (b) ? (a) : (b))

#define TERRAIN_LINES 100
#define TERRAIN_WIDTH 300

// generates the stars
void draw_bg(){
	int limit = MIN((int) LINES * COLS / 2, 8);
	bool dot = FALSE;
	for (int i = 0; i < limit; i++){
		int dot = rand() % 2;
		int y = rand() % LINES + 1;
		int x = rand() % COLS + 1;

        if (dot) mvwprintw(stdscr,y, x, ".");
        else mvwprintw(stdscr ,y, x, "*");
	}
}


char terrain[TERRAIN_LINES][TERRAIN_WIDTH + 1];  // stores terrain lines

void load_terrain(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Failed to open terrain file");
        endwin();
        exit(1);
    }

    int line = 0;
    while (fgets(terrain[line], sizeof(terrain[line]), file) && line < TERRAIN_LINES) {
        terrain[line][strcspn(terrain[line], "\n")] = '\0';  // trim newline
        line++;
    }
    fclose(file);
}

void draw_terrain() {
    for (int i = 0; i < TERRAIN_LINES; i++) {
        mvprintw(i, 0, "%s", terrain[i]);
    }
}

// used to define the border characters for a window
typedef struct _win_border_struct {
    chtype  ls, rs, ts, bs, 
        tl, tr, bl, br;
}WIN_BORDER;

// holds all the information needed to represent a text-based window
typedef struct _WIN_struct {
    int startx, starty;
    int height, width;
    WIN_BORDER border;
}WIN;

int find_ground_y() {
    for (int i = TERRAIN_LINES - 1; i >= 0; i--) {
        for (int j = 0; j < strlen(terrain[i]); j++) {
            if (terrain[i][j] != ' ' && terrain[i][j] != '\t' && terrain[i][j] != '\n' && terrain[i][j] != '\0') {
                return i;
            }
        }
    }
    return LINES - 1; // go to bottom of screen if no terrain found
}

void init_win_params(WIN *p_win);
void create_box(WIN *win, bool flag, bool Left, bool Right);

int main(int argc, char *argv[])
{   
    WIN win;
    int ch;
    
    initscr();
    load_terrain("terrain.txt");
    start_color();
    curs_set(0);

    init_pair(1, COLOR_CYAN, COLOR_BLACK);
    init_pair(2, COLOR_WHITE, COLOR_BLACK);
    init_pair(3, COLOR_RED, COLOR_BLACK);
    init_pair(4, COLOR_GREEN, COLOR_BLACK);

    init_win_params(&win);

    attron(COLOR_PAIR(1));
    printw("Press F1 to exit");
    refresh();
    attroff(COLOR_PAIR(1));
    
    create_box(&win, TRUE, FALSE, FALSE);

    int gravity_counter = 0;
    // represets vertical speed
    int increase_g = 0; 
    const int gravity_delay = 3;
    float velocity_x = 0.0f;
    float accel = 1.0f;
    const float drag = 0.005f;
    int counter = 0;
    int moving_roof = 0;
    bool Left = FALSE;
    bool Right = FALSE;
    int fuel_count = 1000;

    bool game_over = false;

    while (!game_over) {
        clear();
        if (fuel_count <= 0){
            attron(COLOR_PAIR(3));
            mvprintw(LINES / 2, COLS / 2 - 10, "YOU RAN OUT OF FUEL! Press any key to exit.");
            attroff(COLOR_PAIR(3));
            refresh();
            getch();
            game_over = true;
            break;  
        }
        draw_terrain();
        draw_bg();

        // top collision line (goes down slowly) (secret)
        counter++;
        if(counter > 10){
            mvprintw(moving_roof+4, 20, "You took too long so the roof is closing in!");
            if ((counter % 10) == 0){
                moving_roof +=2;
            }
        }        

        cbreak();
        keypad(stdscr, TRUE);
        noecho();

        attron(COLOR_PAIR(2));
        mvhline(moving_roof, 0, '=', COLS); 

        mvprintw(LINES - 5, 0, "Fuel Count = %d", fuel_count);
        mvprintw(LINES - 4, 0, "Vertical Speed (g): %d", increase_g);
        mvprintw(LINES - 3, 0, "Horizontal Velocity: %.2f", velocity_x);
        mvprintw(LINES - 2, 0, "Ship Y: %d, Ship X: %d", win.starty, win.startx); // For debugging
        attroff(COLOR_PAIR(2));
        refresh();

        //movement and collision check
        int predicted_delta_y = 0;
        int predicted_delta_x = 0;

        //  gravity
        gravity_counter++;
        if (gravity_counter >= gravity_delay) {
            predicted_delta_y++;
            increase_g++; 
            gravity_counter = 0; 
        }
        // accerlerating gravity
        if (increase_g >= 3) {
            predicted_delta_y++;
            if (increase_g >= 5) {
                predicted_delta_y++;
            }
        }

        //horizontal movement
        if (fabs(velocity_x) > 0.01f) {
            predicted_delta_x = (int)roundf(velocity_x);
        }

        int original_ship_bottom_y = win.starty + win.height;
        int original_ship_right_x = win.startx + win.width;

        bool collided_this_frame = false;

        // iterate through each vertical step
        for (int dy = 0; dy <= predicted_delta_y; dy++) {
            // iterate through each horizontal step 
            int start_x_check = (predicted_delta_x > 0) ? 0 : predicted_delta_x;
            int end_x_check = (predicted_delta_x > 0) ? predicted_delta_x : 0;
            
            for (int dx = start_x_check; dx <= end_x_check; dx++) {
                // check all points along the bottom of the spaceship for current position
                for (int check_x_offset = 0; check_x_offset <= win.width; check_x_offset++) {
                    int check_x = win.startx + dx + check_x_offset;
                    int check_y = win.starty + dy + win.height; // bottom of the ship's current position

                    if (check_y >= 0 && check_y < TERRAIN_LINES &&
                        check_x >= 0 && check_x >= 0 && check_x < TERRAIN_WIDTH) { // Added check_x >= 0
                        
                        // checks if terrain line has enough characters to check at `check_x`
                        if (check_x < strlen(terrain[check_y])) { 
                            char terrain_char = terrain[check_y][check_x];

                            if (terrain_char != ' ' && terrain_char != '\0') {
                                create_box(&win, FALSE, Left, Right); 

                                win.starty += dy; // move ship to collision point vertically
                                win.startx += dx; // Move ship to collision point horizontally

                                if (terrain_char == '_') {
                                    if (increase_g < 4 && fabs(velocity_x) < 2.0f) {
                                        attron(COLOR_PAIR(4));
                                        mvprintw(LINES / 2, COLS / 2 - 10, "SAFE LANDING! Press any key to exit.");
                                        attroff(COLOR_PAIR(4));
                                        game_over = true;
                                    } else {
                                        attron(COLOR_PAIR(3));
                                        mvprintw(LINES / 2, COLS / 2 - 10, "HARD LANDING! Ship damaged. Press any key to exit.");
                                        attroff(COLOR_PAIR(3));
                                        game_over = true;
                                    }
                                } else if (terrain_char == '/' || terrain_char == '\\') {
                                    attron(COLOR_PAIR(3));
                                    mvprintw(LINES / 2, COLS / 2 - 10, "CRASH! You hit the terrain. Press any key to exit.");
                                    attroff(COLOR_PAIR(3));
                                    game_over = true;
                                }
                                collided_this_frame = true;
                                if (game_over) {
                                    refresh();
                                    sleep(3);
                                    getch();
                                    break; 
                                }
                            }
                        }
                    }
                    if (collided_this_frame) break; 
                }
                if (collided_this_frame) break; 
            }
            if (collided_this_frame) break; 
        }


        // move the ship aif no collision 
        if (!game_over && !collided_this_frame) {
            // Apply horizontal velocity
            create_box(&win, FALSE, Left, Right); 
            win.startx += predicted_delta_x;
            win.starty += predicted_delta_y; 

            // drag to slow down over time
            if (velocity_x > 0) {
                velocity_x -= drag;
                if (velocity_x < 0) velocity_x = 0; 
            } else if (velocity_x < 0) {
                velocity_x += drag;
                if (velocity_x > 0) velocity_x = 0; 
            }

            //borders
            if (win.startx < 0)
                win.startx = 0;
            if (win.startx + win.width > COLS)
                win.startx = COLS - win.width;

            if (win.starty < 0){
                win.starty = 0;
            }

            // collision check for shrinking roof, PUT A HOLE INT HE ROOF IN THE CORNER, that will be your suprise
            if (win.starty <= moving_roof){
                attron(COLOR_PAIR(3));
                mvprintw(LINES / 2, COLS / 2 - 10, "CRASH! You hit the closing roof. Press any key to exit.");
                refresh(); 
                sleep(3);
                attroff(COLOR_PAIR(3));
                getch();
                game_over = true;
            }
        }

        // non-blocking input
        timeout(0);        
        ch = getch();
        timeout(-1);
        
        if (!game_over) {
            switch (ch) {
                case KEY_LEFT:
                    velocity_x -= accel;
                    Left = TRUE;
                    Right = FALSE;
                    fuel_count -= 20;
                    // increase_g = 0; 
                    break;
                case KEY_RIGHT:
                    velocity_x += accel;
                    Left = FALSE;
                    Right = TRUE;
                    fuel_count -= 20;
                    // increase_g = 0; 
                    break;
                case KEY_UP:
                    create_box(&win, FALSE, Left, Right); 
                    win.starty -= 3;   // stronger jump!
                    increase_g = 0; 
                    fuel_count -= 20;
                    break;
                case KEY_F(1):
                    game_over = true;
                    break;
            }
        }

        //re-draw box only if game is not over
        if (!game_over) {
            create_box(&win, TRUE, Left, Right);
        }

        usleep(100000); // 100ms = 10 FPS
    }
    endwin();
    return 0;
}

void init_win_params(WIN *p_win)
{
    p_win->height = 4;
    p_win->width = 3;
    p_win->starty = 5;
    p_win->startx = (COLS - p_win->width)/2;
    
    p_win->border.ls = '|';
    p_win->border.rs = '|';
    p_win->border.ts = '^';
    p_win->border.bs = '#';
    p_win->border.tl = '/';
    p_win->border.tr = '\\';
    p_win->border.bl = '[';
    p_win->border.br = ']';
}

void create_box(WIN *p_win, bool flag, bool Left, bool Right)
{   int i, j;
    int x, y, w, h;

    x = p_win->startx;
    y = p_win->starty;
    w = p_win->width;
    h = p_win->height;

    if(flag == TRUE){
        attron(COLOR_PAIR(2));
        if (Left == TRUE){
            mvaddch(y, x, p_win->border.tl);
            mvaddch(y, x + w, '/');
            mvaddch(y + h, x, p_win->border.bl);
            mvaddch(y + h, x + w, ']');
            mvhline(y, x + 1, p_win->border.ts, w - 2);
            mvhline(y + h, x + 1, p_win->border.bs, w - 2);
            mvvline(y + 1, x, '|', h - 1);
            mvvline(y + 1, x + w, '|', h - 1);
        } 
        else if(Right == TRUE){
            mvaddch(y, x, '\\');    
            mvaddch(y, x + w, '\\');   
            mvaddch(y + h, x, '[');          
            mvaddch(y + h, x + w, p_win->border.br); 
            mvhline(y, x + 1, p_win->border.ts, w - 2);  
            mvhline(y + h, x + 1, p_win->border.bs, w - 2);
            mvvline(y + 1, x, '|', h - 1);     
            mvvline(y + 1, x + w, '|', h - 1); 
        }
        else {
            mvaddch(y, x, p_win->border.tl);  
            mvaddch(y, x + w, p_win->border.tr); 
            mvaddch(y + h, x, p_win->border.bl);  
            mvaddch(y + h, x + w, p_win->border.br);
            mvhline(y, x + 1, p_win->border.ts, w - 1);  
            mvhline(y + h, x + 1, p_win->border.bs, w - 1); 
            mvvline(y + 1, x, p_win->border.ls, h - 1); 
            mvvline(y + 1, x + w, p_win->border.rs, h - 1); 
        }
        attroff(COLOR_PAIR(2));
    }
    else {
        for(j = y; j <= y + h; ++j)
            for(i = x; i <= x + w; ++i)
                mvaddch(j, i, ' ');
    }
    refresh();
}

