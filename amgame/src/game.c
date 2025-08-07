// amgame/src/game.c

#include <game.h>
#include <klib.h> //  putc, srand 

#define FPS 10    // 

// ---  ---
static void puts(const char *s) {
  for (; *s; s++) {
    putch(*s); // putc klib.h 
  }
}

// ---  ---
int screen_w, screen_h;
int mw, mh;
int px, py;
int rx, ry;
int x1, y1;
int x2, y2;
uint32_t color;
int game_over;

// ---  ---
void init_screen();
void reset_positions();
void reset();
void read_keyy();
void move();
void clean();
void display();
void draw_rectt(int x, int y, int w, int h, uint32_t color);

int main() {
  ioe_init();

  AM_TIMER_UPTIME_T uptime;
  ioe_read(AM_TIMER_UPTIME, &uptime);
  srand(uptime.us);

  init_screen();
  color = 0xffffff;

  uint64_t next_frame = 0;
 while (1) {
    // 1. 等待帧同步
    ioe_read(AM_TIMER_UPTIME, &uptime);
    while (uptime.us < next_frame) {
      ioe_read(AM_TIMER_UPTIME, &uptime);
    }

    // 2. 读取玩家输入
    read_keyy(); // 这个函数会改变 px, py

    // 3. 电脑移动
    if (!game_over) {
      move(); // 电脑移动，改变 x1, y1, x2, y2
    }

    // 4. 在所有移动都发生后，进行本轮的最终状态结算
    if (!game_over) {
      if (px == rx && py == ry) {
        puts("You win! Press any key to restart.\n");
        game_over = 1;
      } else if ((px == x1 && py == y1) || (px == x2 && py == y2)) {
        // 这个判断现在是在你和电脑都移动之后，是本帧的最终结果
        puts("You lost! Press any key to restart.\n");
        game_over = 1;
      }
    }
    
    // 5. 渲染最终结果
    clean();
    display();

    // 6. 准备下一帧
    next_frame = uptime.us + 1000000 / FPS;
}
  return 0;
}

void read_keyy() {
  AM_INPUT_KEYBRD_T event = { .keycode = AM_KEY_NONE };
  ioe_read(AM_INPUT_KEYBRD, &event);

  if (event.keycode != AM_KEY_NONE && event.keydown) {
    if (event.keycode == AM_KEY_ESCAPE) {
      halt(0);
    }

    if (game_over) {
      reset();
      return;
    }
    
    switch (event.keycode) {
      case 77: /* UP */     if (py > 0) py--; break; 
      case 78: /* DOWN */   if (py < mh - 1) py++; break; 
      case 79: /* LEFT */   if (px > 0) px--; break; 
      case 80: /* RIGHT */  if (px < mw - 1) px++; break; 
      default: break;
    }
  }
}

void init_screen() {
  AM_GPU_CONFIG_T info = {0};
  ioe_read(AM_GPU_CONFIG, &info);
  screen_w = info.width;
  screen_h = info.height;
  mw = screen_w / SIDE;
  mh = screen_h / SIDE;
  game_over = 0;
  reset_positions();
}

void reset_positions() {
    px = 0; py = 0;
    do {
        rx = rand() % mw;
        ry = rand() % mh;
    } while (rx == px && ry == py);
    do {
        x1 = rand() % mw;
        y1 = rand() % mh;
    } while ((x1 == rx && y1 == ry) || (x1 == px && y1 == py));
    do {
        x2 = rand() % mw;
        y2 = rand() % mh;
    } while ((x2 == rx && y2 == ry) || (x2 == x1 && y2 == y1) || (x2 == px && y2 == py));
}

void reset() {
    game_over = 0;
    reset_positions();
}

void move() {
    int next_x1 = x1, next_y1 = y1;
    
    switch (rand() % 4) {
        case 0: if (y1 > 0) next_y1--; break;
        case 1: if (x1 > 0) next_x1--; break;
        case 2: if (x1 < mw - 1) next_x1++; break;
        case 3: if (y1 < mh - 1) next_y1++; break;
    }
    
    if (next_x1 != px || next_y1 != py) {
        x1 = next_x1;
        y1 = next_y1;
    }

 
    int next_x2 = x2, next_y2 = y2;


    switch (rand() % 4) {
        case 0: if (y2 > 0) next_y2--; break;
        case 1: if (x2 > 0) next_x2--; break;
        case 2: if (x2 < mw - 1) next_x2++; break;
        case 3: if (y2 < mh - 1) next_y2++; break;
    }

    if ((next_x2 != px || next_y2 != py) && (next_x2 != x1 || next_y2 != y1)) {
        x2 = next_x2;
        y2 = next_y2;
    }
}

void clean() {
    for (int y = 0; y < mh; y++) {
        for (int x = 0; x < mw; x++) {
            draw_rectt(x * SIDE, y * SIDE, SIDE, SIDE, 0x000000);
        }
    }
}

void display() {
    draw_rectt(rx * SIDE, ry * SIDE, SIDE, SIDE, 0xff0000);
    draw_rectt(x1 * SIDE, y1 * SIDE, SIDE, SIDE, 0x00ff00);
    draw_rectt(x2 * SIDE, y2 * SIDE, SIDE, SIDE, 0x0000ff);
    draw_rectt(px * SIDE, py * SIDE, SIDE, SIDE, color);
}

void draw_rectt(int x, int y, int w, int h, uint32_t color) {
  if (x + w > screen_w) w = screen_w - x;
  if (y + h > screen_h) h = screen_h - y;
  if (w <= 0 || h <= 0) return;

  uint32_t pixels[w * h];
  for (int i = 0; i < w * h; i++) {
    pixels[i] = color;
  }
  
  AM_GPU_FBDRAW_T ctl = {
    .x = x, .y = y, .w = w, .h = h, .sync = true,
    .pixels = pixels,
  };
  ioe_write(AM_GPU_FBDRAW, &ctl);
}
