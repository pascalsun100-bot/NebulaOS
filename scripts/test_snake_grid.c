/* 主机单元测试。链接时丢弃无需执行的 VGA 和中断函数。 */
#include "../apps/snake.c"
int main(void) {
    for (int y=0;y<BOARD_H;y++) {
        for (int x=0;x<BOARD_W;x++) {
            int p = y * BOARD_W + x;
            if (next_head(p, 1) != (x == BOARD_W-1 ? y*BOARD_W : p+1)) return 1;
            if (next_head(p,-1) != (x == 0 ? p+BOARD_W-1 : p-1)) return 2;
            if (next_head(p,BOARD_W) != (y == BOARD_H-1 ? x : p+BOARD_W)) return 3;
            if (next_head(p,-BOARD_W) != (y == 0 ? p+BOARD_N-BOARD_W : p-BOARD_W)) return 4;
        }
    }
    /* 蛇头在第一行最右侧，下一步回到第一行最左侧。 */
    int dest=next_head(BOARD_W-1,1);
    snake_body[0]=BOARD_W-1;
    snake_body[1]=2*BOARD_W-1;
    snake_body[2]=BOARD_W;
    snake_body[3]=0;
    snake_body[4]=1;
    if (!snake_contains(dest,5-1)) return 5; /* 目标是身体 */
    if (snake_contains(dest,4-1)) return 6;  /* 目标是本步腾出的尾部 */
    return 0;
}
