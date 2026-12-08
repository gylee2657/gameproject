#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <conio.h>
#include <windows.h>

#define OFF_ROAD_SPEED 5.0
#define VIEW_ROWS 19
#define VIEW_COLS 49
#define TRACK_LEN 160
#define SEGMENT_LEN 40
#define ROAD_HALF_WIDTH 6
#define TARGET_LAPS 3

typedef enum {
    CAR_SPEED = 1,
    CAR_BALANCED = 2,
    CAR_CORNER = 3
} CarType;

typedef enum {
    TRACK_FIXED_1 = 1,
    TRACK_FIXED_2 = 2,
    TRACK_FIXED_3 = 3,
    TRACK_RANDOM = 4
} TrackMode;

typedef enum {
    PAT_STRAIGHT = 0,
    PAT_S_CURVE = 1,
    PAT_WIDE_CORNER = 2,
    PAT_CONTINUOUS_CORNER = 3
} PatternType;

typedef struct {
    CarType type;
    double max_speed;
    double accel;
    double cornering;
} CarSetting;

typedef struct {
    TrackMode mode;
    int is_random;
    int center_x[TRACK_LEN];
} TrackMap;

typedef struct {
    double progress;
    double car_x;
    double speed;
    int on_road;
    int current_lap;
    int finished;
    int off_road_count;
    double elapsed_sec;
} CarRun;

typedef struct {
    int throttle;
    int steer;
    int throttle_hold;
    int steer_hold;
    int quit;
} KeyInput;

void init_car_setting(CarSetting* setting) {
    setting->type = CAR_BALANCED;
    setting->max_speed = 0.0;
    setting->accel = 0.0;
    setting->cornering = 0.0;
}

void init_track_map(TrackMap* track) {
    track->mode = TRACK_FIXED_1;
    track->is_random = 0;
    for (int i = 0; i < TRACK_LEN; i++) {
        track->center_x[i] = VIEW_COLS / 2;
    }
}

void init_car_run(CarRun* car, const TrackMap* track) {
    car->progress = 0.0;
    car->car_x = (double)track->center_x[0];
    car->speed = 0.0;
    car->on_road = 1;
    car->current_lap = 1;
    car->finished = 0;
    car->off_road_count = 0;
    car->elapsed_sec = 0.0;
}

void init_key_input(KeyInput* input) {
    input->throttle = 0;
    input->steer = 0;
    input->throttle_hold = 0;
    input->steer_hold = 0;
    input->quit = 0;
}

void flush_input_buffer(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {}
}

int select_track_number(void) {
    int choice = 0;
    while (1) {
        printf("맵을 고르세요 (1: S자, 2: 와이드 코너, 3: 연속 코너, 4: 랜덤): ");
        if (scanf_s("%d", &choice) != 1) {
            flush_input_buffer();
            printf("1, 2, 3, 4 중 고르세요.\n");
            continue;
        }
        if (choice >= 1 && choice <= 4) {
            return choice;
        }
        printf("1, 2, 3, 4 중 고르세요.\n");
    }
}

int select_car_number(void) {
    int choice = 0;
    while (1) {
        printf("차를 고르세요 (스피드형 1, 밸런스형 2, 코너형 3): ");
        if (scanf_s("%d", &choice) != 1) {
            flush_input_buffer();
            printf("1, 2, 3 중 고르세요.\n");
            continue;
        }
        if (choice >= 1 && choice <= 3) {
            return choice;
        }
        printf("1, 2, 3 중 고르세요.\n");
    }
}

void apply_car_choice(CarSetting* setting, int choice) {
    if (choice == 1) {
        setting->type = CAR_SPEED;
        setting->max_speed = 140.0;
        setting->accel = 45.0;
        setting->cornering = 15.0;
    }
    else if (choice == 2) {
        setting->type = CAR_BALANCED;
        setting->max_speed = 120.0;
        setting->accel = 42.0;
        setting->cornering = 18.0;
    }
    else if (choice == 3) {
        setting->type = CAR_CORNER;
        setting->max_speed = 105.0;
        setting->accel = 40.0;
        setting->cornering = 24.0;
    }
}

void update_input_holds(KeyInput* input) {
    if (input->throttle_hold > 0) {
        input->throttle_hold--;
        if (input->throttle_hold == 0) input->throttle = 0;
    }
    if (input->steer_hold > 0) {
        input->steer_hold--;
        if (input->steer_hold == 0) input->steer = 0;
    }
}

void apply_single_key(KeyInput* input, int ch) {
    if (ch == 'w' || ch == 'W' || ch == 72) {
        input->throttle = 1;
        input->throttle_hold = 4;
    }
    else if (ch == 's' || ch == 'S' || ch == 80) {
        input->throttle = -1;
        input->throttle_hold = 4;
    }
    else if (ch == 'a' || ch == 'A' || ch == 75) {
        input->steer = -1;
        input->steer_hold = 2;
    }
    else if (ch == 'd' || ch == 'D' || ch == 77) {
        input->steer = 1;
        input->steer_hold = 2;
    }
    else if (ch == 'q' || ch == 'Q') {
        input->quit = 1;
    }
}

void read_keyboard_input(KeyInput* input) {
    update_input_holds(input);
    while (_kbhit()) {
        int ch = _getch();
        if (ch == 224 || ch == 0) {
            ch = _getch();
        }
        apply_single_key(input, ch);
    }
}

int clamp_center_x(int cx, int min_cx, int max_cx) {
    if (cx < min_cx) return min_cx;
    if (cx > max_cx) return max_cx;
    return cx;
}

int step_toward_home(int cx, int base_cx) {
    int diff = base_cx - cx;
    if (diff >= 2) return 2;
    if (diff == 1) return 1;
    if (diff <= -2) return -2;
    if (diff == -1) return -1;
    return 0;
}

int calc_fixed_step(TrackMode mode, int idx, int cx) {
    int base_cx = VIEW_COLS / 2;
    if (idx > TRACK_LEN - 25) {
        return step_toward_home(cx, base_cx);
    }
    if (mode == TRACK_FIXED_1) {
        if (idx < 28) return 0;
        if (idx < 58) return -1;
        if (idx < 98) return 1;
        if (idx < 125) return -1;
        return 0;
    }
    if (mode == TRACK_FIXED_2) {
        if (idx < 45) return -2;
        if (idx < 95) return 0;
        if (idx < 125) return 2;
        return 0;
    }
    if (idx < 24) return -1;
    if (idx < 52) return 1;
    if (idx < 80) return -1;
    if (idx < 108) return 1;
    return step_toward_home(cx, base_cx);
}

int calc_pattern_step(PatternType pat, int local_idx, int dir_sign) {
    if (pat == PAT_STRAIGHT) {
        return 0;
    }
    if (pat == PAT_S_CURVE) {
        if (local_idx < 12) return dir_sign;
        if (local_idx < 28) return -dir_sign;
        return 0;
    }
    if (pat == PAT_WIDE_CORNER) {
        if (local_idx < 14) return dir_sign * 2;
        if (local_idx < 26) return 0;
        return -dir_sign;
    }
    if (local_idx < 10) return dir_sign;
    if (local_idx < 20) return -dir_sign;
    if (local_idx < 30) return dir_sign;
    return -dir_sign;
}

void build_random_track(TrackMap* track, int min_cx, int max_cx) {
    int base_cx = VIEW_COLS / 2;
    int cx = base_cx;
    int seg_count = TRACK_LEN / SEGMENT_LEN;

    for (int s = 0; s < seg_count; s++) {
        PatternType pat = (PatternType)(rand() % 4);
        int dir_sign = (rand() % 2 == 0) ? -1 : 1;

        for (int i = 0; i < SEGMENT_LEN; i++) {
            int idx = s * SEGMENT_LEN + i;
            if (idx >= TRACK_LEN) break;

            int step = 0;
            if (idx > TRACK_LEN - 25) {
                step = step_toward_home(cx, base_cx);
            }
            else {
                step = calc_pattern_step(pat, i, dir_sign);
            }
            cx = clamp_center_x(cx + step, min_cx, max_cx);
            track->center_x[idx] = cx;
        }
    }
}

void build_track_map(TrackMap* track, int choice) {
    int cx = VIEW_COLS / 2;
    int min_cx = ROAD_HALF_WIDTH + 4;
    int max_cx = VIEW_COLS - ROAD_HALF_WIDTH - 5;

    track->mode = (TrackMode)choice;
    track->is_random = (choice == TRACK_RANDOM) ? 1 : 0;

    if (track->mode == TRACK_RANDOM) {
        build_random_track(track, min_cx, max_cx);
        return;
    }

    for (int i = 0; i < TRACK_LEN; i++) {
        int step = calc_fixed_step(track->mode, i, cx);
        cx = clamp_center_x(cx + step, min_cx, max_cx);
        track->center_x[i] = cx;
    }
}

int get_track_index(double progress) {
    int idx = ((int)floor(progress)) % TRACK_LEN;
    if (idx < 0) idx += TRACK_LEN;
    return idx;
}

void update_road_status(CarRun* car, const TrackMap* track) {
    int prev_on_road = car->on_road;
    int idx = get_track_index(car->progress);
    int cx = track->center_x[idx];
    int col = (int)round(car->car_x);

    if (col > cx - ROAD_HALF_WIDTH && col < cx + ROAD_HALF_WIDTH) {
        car->on_road = 1;
    }
    else {
        car->on_road = 0;
        if (prev_on_road == 1) {
            car->off_road_count++;
        }
    }
}

void update_speed(CarRun* car, const CarSetting* setting, int throttle, double dt) {
    if (throttle > 0) {
        car->speed += setting->accel * dt;
    }
    else if (throttle < 0) {
        car->speed -= setting->accel * 1.5 * dt;
    }
    else {
        car->speed *= 0.97;
    }

    if (car->speed > setting->max_speed) car->speed = setting->max_speed;
    if (car->speed < 0.0) car->speed = 0.0;
    if (!car->on_road && car->speed > OFF_ROAD_SPEED) {
        car->speed = OFF_ROAD_SPEED;
    }
}

void update_position(CarRun* car, const CarSetting* setting, int steer, double dt) {
    if (steer != 0) {
        car->car_x += steer * setting->cornering * dt * 0.65;
        if (car->car_x < 1.0) car->car_x = 1.0;
        if (car->car_x > VIEW_COLS - 2) car->car_x = (double)(VIEW_COLS - 2);
    }
    car->progress += car->speed * dt * 0.14;
}

void update_lap_progress(CarRun* car) {
    int completed_laps = (int)floor(car->progress / (double)TRACK_LEN);
    int next_lap = completed_laps + 1;

    if (next_lap > TARGET_LAPS) {
        car->current_lap = TARGET_LAPS;
        car->finished = 1;
    }
    else {
        car->current_lap = next_lap;
    }
}

void step_car_run(CarRun* car, const CarSetting* setting, const TrackMap* track,
    const KeyInput* input, double dt) {
    if (car->finished) return;

    car->elapsed_sec += dt;
    update_road_status(car, track);
    update_speed(car, setting, input->throttle, dt);
    update_position(car, setting, input->steer, dt);
    update_road_status(car, track);
    if (!car->on_road && car->speed > OFF_ROAD_SPEED) {
        car->speed = OFF_ROAD_SPEED;
    }
    update_lap_progress(car);
}

void move_cursor_top(void) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD pos = { 0, 0 };
    SetConsoleCursorPosition(hOut, pos);
}

void print_road_row(const TrackMap* track, int world_pos, int is_car_row,
    int car_view_c, int is_start_line) {
    int idx = world_pos % TRACK_LEN;
    if (idx < 0) idx += TRACK_LEN;

    int cx = track->center_x[idx];
    int left_wall = cx - ROAD_HALF_WIDTH;
    int right_wall = cx + ROAD_HALF_WIDTH;

    for (int c = 0; c < VIEW_COLS; c++) {
        if (is_car_row && c == car_view_c) {
            printf("A");
        }
        else if (c == left_wall || c == right_wall) {
            printf("|");
        }
        else if (c > left_wall && c < right_wall) {
            printf("%c", is_start_line ? '=' : '.');
        }
        else {
            printf(" ");
        }
    }
    printf("\n");
}

void render_scrolling_road(const TrackMap* track, const CarRun* car) {
    int car_view_r = VIEW_ROWS - 4;
    int car_view_c = (int)round(car->car_x);
    int base_idx = (int)floor(car->progress);

    printf("=== LAP: %d / %d | 시간: %.1f초 | W/↑: 가속 | A/D(←/→): 좌우 | Q: 종료 ===\n",
        car->current_lap, TARGET_LAPS, car->elapsed_sec);
    printf("=== | : 경계선, = : 랩 시작선, . : 도로, A : 내 차                       ===\n\n");

    for (int r = 0; r < VIEW_ROWS; r++) {
        int ahead = car_view_r - r;
        int world_pos = base_idx + ahead;
        int track_idx = world_pos % TRACK_LEN;
        if (track_idx < 0) track_idx += TRACK_LEN;

        int is_start_line = (world_pos >= 0 && track_idx == 0) ? 1 : 0;
        int is_car_row = (r == car_view_r) ? 1 : 0;
        print_road_row(track, world_pos, is_car_row, car_view_c, is_start_line);
    }

    printf("\n판정: %s | 속도: %.1f km/h | 진행거리: %.1f          \n",
        car->on_road ? "도로 위(정상 주행)" : "라인 밖(속도 5.0 km/h 제한)",
        car->speed, car->progress);
}

void print_race_result(const TrackMap* track, const CarSetting* setting, const CarRun* car) {
    system("cls");
    printf("==============================\n");
    if (car->finished) {
        printf("   3랩 완주 성공! 축하합니다!\n");
    }
    else {
        printf("   주행이 종료되었습니다.\n");
    }
    printf("==============================\n");
    printf("선택 맵 모드 : %d\n", track->mode);
    printf("선택 차량 타입: %d\n", setting->type);
    printf("도달 랩       : %d / %d LAP\n", car->current_lap, TARGET_LAPS);
    printf("총 주행 시간  : %.1f초\n", car->elapsed_sec);
    printf("도로 이탈 횟수: %d회\n", car->off_road_count);
    printf("==============================\n");
}

int main(void) {
    TrackMap track_map;
    CarSetting car_setting;
    CarRun car_run;
    KeyInput key_input;
    int track_choice = 0;
    int car_choice = 0;

    srand((unsigned int)time(NULL) ^ (unsigned int)GetTickCount());
    printf("레이싱 게임 시작!\n");

    init_track_map(&track_map);
    init_car_setting(&car_setting);
    init_key_input(&key_input);

    track_choice = select_track_number();
    build_track_map(&track_map, track_choice);

    car_choice = select_car_number();
    apply_car_choice(&car_setting, car_choice);

    init_car_run(&car_run, &track_map);
    update_road_status(&car_run, &track_map);

    system("cls");

    while (!key_input.quit && !car_run.finished) {
        read_keyboard_input(&key_input);
        step_car_run(&car_run, &car_setting, &track_map, &key_input, 0.15);
        move_cursor_top();
        render_scrolling_road(&track_map, &car_run);
        Sleep(80);
    }

    print_race_result(&track_map, &car_setting, &car_run);
    return 0;
}
