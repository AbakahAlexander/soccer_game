#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "asset.h"
#include "asset_cache.h"
#include "collision.h"
#include "forces.h"
#include "sdl_wrapper.h"

const vector_t MIN = {0, 0};
const vector_t MAX = {1000, 500};

const vector_t START_POS = {500, 30};
const vector_t RESET_POS = {500, 45};
const vector_t BASE_OBJ_VEL = {30, 0};
const double EXTRA_VEL_MULT = 10;
const double VEL_MULT_PROB = 0.2;

const double OUTER_RADIUS = 15;
const double INNER_RADIUS = 15;
const size_t PLAYER_HEIGHT = 30;
const vector_t PLAYER_WIDTH = {30, 70};
const vector_t PLAYER_SPACING = {100, 100};
const size_t PLAYERS_PER_ROW = 2;
const size_t FROG_NUM_POINTS = 20;

const color_t OBS_COLOR = (color_t){0.2, 0.2, 0.3};
const color_t FROG_COLOR = (color_t){0.1, 0.9, 0.2};

// constants to create invaders
const int16_t H_STEP = 20;
const int16_t V_STEP = 40;
const size_t ROWS = 3;
const size_t NUM_PLAYERS = 6;

const size_t BODY_ASSETS = 2;

const char *FROGGER_PATH = "assets/frogger.png";
const char *LOG_PATH = "assets/log.png";
const char *BACKGROUND_PATH = "assets/frogger-background.png";
const char *SOCCER_FIELD_PATH = "assets/soccer-field-307046_1280.png";
const char *SOCCER_BALL = "assets/soccer_ball.png";
const char *BARCA_PATH = "assets/Barca.png";
const char *REAL_MADRID = "assets/real_madrid.png";
const char *PLAYER_OPPOSITE = "assets/players/opposite.png";
const char *PLAYER_FORWARD = "assets/players/front_direction.png";
const char *GOAL_POST = "assets/field/goal_post_1.png";

struct state {
  body_t *ball;
  scene_t *scene;
  int16_t points;
  double time_elapsed;

  SDL_Texture *Message;
  SDL_Surface *surfaceMessage;
  SDL_Rect *Message_rect;

  double score_one;
  double score_two;

  bool game_over;
  bool is_printed;
};

body_t *make_player(size_t w, size_t h, vector_t center) {
  list_t *c = list_init(4, free);
  vector_t *v1 = malloc(sizeof(vector_t));
  *v1 = (vector_t){0, 0};
  list_add(c, v1);

  vector_t *v2 = malloc(sizeof(vector_t));
  *v2 = (vector_t){w, 0};
  list_add(c, v2);

  vector_t *v3 = malloc(sizeof(vector_t));
  *v3 = (vector_t){w, h};
  list_add(c, v3);

  vector_t *v4 = malloc(sizeof(vector_t));
  *v4 = (vector_t){0, h};
  list_add(c, v4);
  body_t *obstacle = body_init(c, 1, OBS_COLOR);
  body_set_centroid(obstacle, center);
  return obstacle;
}

body_t *make_frog(double outer_radius, double inner_radius, vector_t center) {
  center.y += inner_radius;
  list_t *c = list_init(FROG_NUM_POINTS, free);
  for (size_t i = 0; i < FROG_NUM_POINTS; i++) {
    double angle = 2 * M_PI * i / FROG_NUM_POINTS;
    vector_t *v = malloc(sizeof(*v));
    *v = (vector_t){center.x + inner_radius * cos(angle),
                    center.y + outer_radius * sin(angle)};
    list_add(c, v);
  }
  body_t *ball = body_init(c, 1, FROG_COLOR);
  return ball;
}

void wrap_edges(body_t *body) {
  vector_t centroid = body_get_centroid(body);
  if (centroid.x > MAX.x) {
    body_set_centroid(body, (vector_t){MIN.x, centroid.y});
  } else if (centroid.x < MIN.x) {
    body_set_centroid(body, (vector_t){MAX.x, centroid.y});
  } else if (centroid.y > MAX.y) {
    body_set_centroid(body, (vector_t){centroid.x, MIN.y});
  } else if (centroid.y < MIN.y) {
    body_set_centroid(body, (vector_t){centroid.x, MAX.y});
  }
}

void reset_user(body_t *body) { body_set_centroid(body, RESET_POS); }

void reset_user_handler(body_t *body1, body_t *body2, vector_t axis, void *aux,
                        double force_const) {
  reset_user(body1);
}

void player_wrap_edges(state_t *state) {
  body_t *player = scene_get_body(state->scene, 0);
  vector_t centroid = body_get_centroid(player);
  if (centroid.y > MAX.y - V_STEP) {
    state->points += 1;
    reset_user(player);
    fprintf(stdout, "You have %d points!\n", state->points);
  }
}

void on_key(char key, key_event_type_t type, double held_time, state_t *state) {
  body_t *ball = scene_get_body(state->scene, 0);
  vector_t translation = (vector_t){0, 0};
  if (type == KEY_PRESSED && type != KEY_RELEASED) {
    switch (key) {
    case LEFT_ARROW:
      translation.x = -H_STEP;
      break;
    case RIGHT_ARROW:
      translation.x = H_STEP;
      break;
    case UP_ARROW:
      translation.y = V_STEP;
      break;
    case DOWN_ARROW:
      if (body_get_centroid(ball).y > START_POS.y) {
        translation.y = -V_STEP;
      }
      break;
    }
    vector_t new_centroid = vec_add(body_get_centroid(ball), translation);
    body_set_centroid(ball, new_centroid);
  }
}

double rand_double(double low, double high) {
  return (high - low) * rand() / RAND_MAX + low;
}

void create_team(state_t *state, double start_x, bool is_opposite, int direction) {
  const char *image = is_opposite ? PLAYER_OPPOSITE : PLAYER_FORWARD;
  for(size_t i = 0; i < NUM_PLAYERS; i++){
    double w = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
    size_t row = i / PLAYERS_PER_ROW;
    size_t col = i % PLAYERS_PER_ROW;
    double x = start_x + direction  *(col * PLAYER_SPACING.x);
    double y = 150 + (PLAYER_SPACING.y * row);
    body_t *player = make_player(w, PLAYER_HEIGHT, (vector_t){x,y});
    scene_add_body(state->scene, player);
    asset_make_image_with_body(image, player);
  }
}

SDL_Texture *render_text(SDL_Surface *surfaceMessage, SDL_Rect *Message_rect) {
  SDL_Texture *Message = sdl_get_text_texture(surfaceMessage);

  Message_rect->x = 450;
  Message_rect->y = 0;
  Message_rect->w = 100;
  Message_rect->h = 50;

  return Message;
}

state_t *emscripten_init() {
  asset_cache_init();
  TTF_Init();
  sdl_init(MIN, MAX);
  state_t *state = malloc(sizeof(state_t));
  state->points = 0;
  srand(time(NULL));
  state->scene = scene_init();

  body_t *ball = make_frog(OUTER_RADIUS, INNER_RADIUS, VEC_ZERO);
  body_set_centroid(ball, RESET_POS);
  state->ball = ball;

  state->time_elapsed = 0;
  state->score_one = 0.0;
  state->score_two = 0.0;

  state->is_printed = false;
  state->game_over=false;

  state->Message_rect = malloc(sizeof(SDL_Rect));

  scene_add_body(state->scene, ball);

  // TODO (task 4c): make the asset for the background image
  asset_make_image(SOCCER_FIELD_PATH, *sdl_get_rect(MIN.x, MIN.y + 50, MAX.x, MAX.y));

  asset_make_image(BARCA_PATH, *sdl_get_rect(100, 0, 150, 70));

  asset_make_image(REAL_MADRID, *sdl_get_rect(700, 0, 150, 70));
  asset_make_image(GOAL_POST, *sdl_get_rect(40, 200, 150, 70));
  // asset_make_image(PLAYER_OPPOSITE, *sdl_get_rect(700, 200, 80, 70));

  // TODO (task 4a): make the asset for the frog image
  asset_make_image_with_body(SOCCER_BALL, state->ball);

  create_team(state, 100, true, 1);
  create_team(state, 750, false, -1);
  sdl_on_key((key_handler_t)on_key);
  return state;
}

bool emscripten_main(state_t *state) {
  if (!state->game_over){
    double dt = time_since_last_tick();
  state->time_elapsed += dt;

  player_wrap_edges(state);
  for (int i = 1; i < scene_bodies(state->scene); i++) {
    wrap_edges(scene_get_body(state->scene, i));
  }
  sdl_clear();
  // sdl_render_scene(state->scene);
  list_t *body_assets = asset_get_asset_list();
  for (size_t i = 0; i < list_size(body_assets); i++) {
    asset_render(list_get(body_assets, i));
  }

  TTF_Font *Sans = TTF_OpenFont("assets/Roboto-Regular.ttf", 24);
  SDL_Color black = {0, 0, 0};
  char buffer_text[64];
  char score_one_text[64];
  char score_two_text[64];
  sprintf(buffer_text, "Time: %.0f", state->time_elapsed);
  sprintf(score_one_text, "%.0f", state->score_one);
  sprintf(score_two_text, "%.0f", state->score_two);
  
  state->surfaceMessage = TTF_RenderText_Solid(Sans, buffer_text, black);
  state->Message = render_text(state->surfaceMessage, state->Message_rect);
  sdl_render_image(state->Message, state->Message_rect);

  if ((int)state->time_elapsed == 3){
    state->score_one = 1.0;
  }

  if ((int)state->time_elapsed == 15){
    state->score_two = 1.0;
  }

  if ((int)state->time_elapsed == 10){

  }

  if ((int)state->time_elapsed == 20){
    state->game_over = true;
  }

  sdl_render_image(render_text(TTF_RenderText_Solid(Sans, score_one_text, black), sdl_get_rect(250, 0, 50, 50)), sdl_get_rect(250, 0, 50, 50));

  sdl_render_image(render_text(TTF_RenderText_Solid(Sans, score_two_text, black), sdl_get_rect(850, 0, 50, 50)), sdl_get_rect(850, 0, 50, 50));

  sdl_show();
  scene_tick(state->scene, dt);

  }

  else if (!state->is_printed){
    printf("Score one: %.0f\n", state->score_one);
    printf("Score two: %.0f\n", state->score_two);
    state->is_printed=true;
  }

  
  
  return state->game_over;
}

void emscripten_free(state_t *state) {
  list_free(asset_get_asset_list());
  scene_free(state->scene);
  SDL_FreeSurface(state->surfaceMessage);
  SDL_DestroyTexture(state->Message);
  free(state->Message_rect);
  asset_cache_destroy();
  free(state);
}