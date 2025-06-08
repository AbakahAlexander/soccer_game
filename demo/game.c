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
#include "vector.h"

// Constants
const color_t BLUE = (color_t){0, 0, 1};
const vector_t MIN = {0, 0};
const vector_t MAX = {1000, 500};

//Fonts
const char *FONT_PATH = "assets/Roboto-Regular.ttf";

const vector_t START_POS = {500, 30};
const vector_t RESET_POS = {500, 210};
const vector_t BASE_OBJ_VEL = {30, 0};
const double EXTRA_VEL_MULT = 10;
const double VEL_MULT_PROB = 0.2;

const double OUTER_RADIUS = 15;
const double INNER_RADIUS = 15;
const size_t PLAYER_HEIGHT = 30;
const vector_t PLAYER_WIDTH = {30, 70};
const vector_t PLAYER_SPACING = {100, 100};
const size_t PLAYERS_PER_ROW = 2;
const size_t BALL_NUM_POINTS = 20;

static const double POSSESSION_RADIUS = 40.0;
static const double PASS_SPEED  = 250; 
static const double SHOOT_SPEED = 450;
static const double CATCHABLE_SPEED   = 40.0; 
static const double PASS_SEARCH_RADIUS = 1000.0;
static double celebration_timer = 0.0;
static const double PENALTY_SUCCESS_RATE = 0.10;
const color_t PLAYER_COLOR = (color_t){0.2, 0.2, 0.3};
const color_t BALL_COLOR = (color_t){0.1, 0.9, 0.2};

// Team configuration constants
const int16_t H_STEP = 20;
const int16_t V_STEP = 40;
const size_t ROWS = 3;
const size_t NUM_PLAYERS = 6;
const size_t BODY_ASSETS = 2;
const size_t NUM_TEAMS = 3;

// Asset paths
const char *SOCCER_FIELD_PATH = "assets/soccer-field-307046_1280.png";
const char *SOCCER_BALL = "assets/soccer_ball.png";
const char *TEAM_ONE_SPRITE = "assets/players/opposite.png";
const char *TEAM_TWO_SPRITE = "assets/players/front_direction.png";
const char *GOAL_POST = "assets/field/goal_post_1.png";
const char *REF_IMG = "assets/ref-img.png";
const char *FANS_SOUND_PATH = "assets/sound/fans.wav";
const char *REF_SOUND_PATH = "assets/sound/ref.wav";
const char *KICK_SOUND_PATH = "assets/sound/kick.wav";
const char *MAIN_BACKGROUND_PATH = "assets/main_background.png";


const char *team_roaster[NUM_TEAMS] = {
   "BEAVER BALLERS",
    "COSMICS FC",
    "TED LASSO",
};

const char *team_forward[NUM_TEAMS] = {
   "assets/players/beaver_sprite_forw.png",
   "assets/players/rlc_sprite_forw.png",
   "assets/players/front_direction.png",
   "assets/players/rlc_sprite_forw.png",
   "assets/players/beaver_sprite_forw.png",
};
const char *team_opponent[NUM_TEAMS] = {
   "assets/players/beaver_sprite_opp.png",
   "assets/players/rlc_sprite_opp.png",
   "assets/players/opposite.png",
   "assets/players/rlc_sprite_opp.png",
   "assets/players/beaver_sprite_opp.png",
};


// Game state enum
typedef enum {
  TEAM_SELECTION,
  LINE_UP,
  GAME_STARTED,
  GAME_OVER,
  PENALTIES
} game_state_t;


// Team ID enum
 typedef enum {
  TEAM_ONE,
  TEAM_TWO
} team_id_t;

static team_id_t scoring_team = TEAM_ONE;

// Player info struct
 typedef struct {
  body_t *player_body;  // Pointer to the player's body
  team_id_t team;       // Which team the player belongs to
  bool team_selected;
} player_info_t;

struct state {
  body_t *ball;
  body_t *referee;
  scene_t *scene;
  int16_t points;
  double time_elapsed;
  list_t *team_players;
  game_state_t stage;
  SDL_Texture *Message;
  SDL_Surface *surfaceMessage;
  SDL_Rect *Message_rect;
  bool team1_selected;
  bool team2_selected;
  size_t team1;
  size_t team2;
  double score_one;
  double score_two;

  bool game_over;
  bool is_printed;

  double free_kick_timer;

  player_info_t *active_one;
  player_info_t *active_two;
  player_info_t *ball_holder; 
  player_info_t *pass_target;

  team_id_t    last_touch;

  vector_t last_move;

  bool         in_penalties;     
  int          penalty_round;     
  int          penalty_score_one; 
  int          penalty_score_two; 
  bool         next_shooter_is_one; 
  size_t       shooter_index;    

  bool want_penalty_kick;
};

// Import functions from the other files
#include "game_entities.c"
#include "game_physics.c"
#include "game_state.c"
#include "game_render.c"
#include "game_controls.c"

static double rand_double(double low, double high) {
    return (high - low) * rand() / RAND_MAX + low;
}

state_t *emscripten_init() {
  asset_cache_init();
  TTF_Init();
  sdl_init(MIN, MAX);
  state_t *state = malloc(sizeof(state_t));
  state->points = 0;
  srand(time(NULL));
  state->scene = scene_init();

  body_t *ball = make_ball(OUTER_RADIUS, INNER_RADIUS, VEC_ZERO);
  body_set_centroid(ball, RESET_POS);
  state->ball = ball;
  state->stage = TEAM_SELECTION;
  state->time_elapsed = 0;
  state->score_one = 0.0;
  state->score_two = 0.0;

  state->active_one = NULL;
  state->active_two = NULL;
  state->ball_holder = NULL;
  state->pass_target = NULL;
  state->referee = NULL;

  state->free_kick_timer = 0.0;

  state->is_printed = false;
  state->game_over=false;

  state->in_penalties       = false;
  state->penalty_round      = 0;
  state->next_shooter_is_one = true;
  state->shooter_index      = 0; 

  state->want_penalty_kick = false;

  state->last_move = (vector_t){0, 0};

  state->last_touch = TEAM_ONE;

  state->Message_rect = malloc(sizeof(SDL_Rect));

  scene_add_body(state->scene, ball);
  sdl_on_key((key_handler_t)on_key);

  return state;
}

bool emscripten_main(state_t *state) {
  sdl_clear();
  double dt = time_since_last_tick();
  if (state->stage == GAME_STARTED && !state->game_over) {
    state->time_elapsed += dt;
  }

  switch (state->stage) {
      case TEAM_SELECTION: {
          asset_reset_asset_list();
          choose_team_screen(state);

          list_t *assets = asset_get_asset_list();
          for (size_t i = 0; i < list_size(assets); i++) {
              asset_render(list_get(assets, i));
          }
          sdl_show();
          return false;
      }

       case LINE_UP:{
            list_t *assets = asset_get_asset_list();
            for (size_t i = 0; i < list_size(assets); i++) {
                asset_render(list_get(assets, i));
            }

            sdl_show();
            return false;
        }

      case GAME_STARTED: {
          if (!state->game_over) {
              // --- 1) Check for 20-second timeout ---
              if (state->time_elapsed >= 90.0) {
                  state->game_over = true;
                  state->stage = GAME_OVER;
                  // You could print final scores here if desired:
                  printf("Scores after game: %.0f – %.0f\n",
                         state->score_one, state->score_two);
                  return false;
              }

              // --- 2) During a free-kick timeout we skip physics but still draw ---
              if (state->free_kick_timer > 0.0) {
                  state->free_kick_timer -= dt;
                  if (state->free_kick_timer < 0.0) {
                      state->free_kick_timer = 0.0;
                  }

                  // Draw all bodies (players + ball):
                  list_t *body_assets = asset_get_asset_list();
                  for (size_t i = 0; i < list_size(body_assets); i++) {
                      asset_render(list_get(body_assets, i));
                  }

                  render_scoreboard(state); 

                  {
                    TTF_Font *SansBig = TTF_OpenFont(FONT_PATH, 48);
                    SDL_Color red = {1, 0, 0};
                    SDL_Surface *freeSurf = TTF_RenderText_Solid(SansBig, "Free kick", red);
                    SDL_Rect freeRect = *sdl_get_rect(450, 200, 200, 60);
                    SDL_Texture *freeTex = sdl_get_text_texture(freeSurf);
                    sdl_render_image(freeTex, &freeRect);
                    SDL_FreeSurface(freeSurf);
                    SDL_DestroyTexture(freeTex);
                    TTF_CloseFont(SansBig);
                  }

                  sdl_show();
                  return false;
              }

              // --- 3) Normal play: update players/ball, draw bodies, advance physics ---
              update_active_players(state);
              maybe_grab_ball(state);
              maybe_complete_pass(state);
              if (state->ball_holder) {
                  body_set_centroid(
                    state->ball,
                    body_get_centroid(state->ball_holder->player_body)
                  );
              }

               create_ref_movement(state); 

               if (state->ball_holder) {
                vector_t holder_v  = body_get_velocity(state->ball_holder->player_body);
                double   holder_sp = sqrt(holder_v.x*holder_v.x + holder_v.y*holder_v.y);
            
                if (holder_sp > 1e-6) {
                    vector_t holder_c = body_get_centroid(state->ball_holder->player_body);
                    const double SLOW_SPEED = 20.0;
                    for (size_t i = 0; i < list_size(state->team_players); i++) {
                        player_info_t *p = list_get(state->team_players, i);
                        if (p->team == state->ball_holder->team && p != state->ball_holder) {
                            vector_t p_c = body_get_centroid(p->player_body);
                            vector_t delta = {
                              holder_c.x - p_c.x,
                              holder_c.y - p_c.y
                            };
                            double dist = sqrt(delta.x*delta.x + delta.y*delta.y);
                            if (dist > 1e-6) {
                                delta.x /= dist;
                                delta.y /= dist;
                            } else {
                                delta = (vector_t){0, 0};
                            }
                            body_set_velocity(p->player_body, (vector_t){
                              delta.x * SLOW_SPEED,
                              delta.y * SLOW_SPEED
                            });
                        }
                    }
                } else {
                    for (size_t i = 0; i < list_size(state->team_players); i++) {
                        player_info_t *p = list_get(state->team_players, i);
                        if (p->team == state->ball_holder->team && p != state->ball_holder) {
                            body_set_velocity(p->player_body, VEC_ZERO);
                        }
                    }
                }
            }
            
            list_t *body_assets = asset_get_asset_list();
            for (size_t i = 0; i < list_size(body_assets); i++) {
              asset_render(list_get(body_assets, i));
            }

              scene_tick(state->scene, dt);

              for (size_t i = 0; i < list_size(state->team_players); i++) {
                player_info_t *p = list_get(state->team_players, i);
                wrap_edges(p->player_body);
            }
            if (state->referee) {
              wrap_edges(state->referee);
          }

              {
                vector_t bc = body_get_centroid(state->ball);
                vector_t bv = body_get_velocity(state->ball);
            
                if (bc.y <= MIN.y) {
                    bc.y = MIN.y;
                    bv.y = -bv.y;
                    body_set_centroid(state->ball, bc);
                    body_set_velocity(state->ball, bv);
                }
                else if (bc.y >= 450) {
                    bc.y = 450;
                    bv.y = -bv.y;
                    body_set_centroid(state->ball, bc);
                    body_set_velocity(state->ball, bv);
                }
            }

              {
                  vector_t bc = body_get_centroid(state->ball);

                  if (bc.x < 0) {
                      bool in_left_goal = (bc.y > 180 && bc.y < 240);
                      if (in_left_goal) {
                          state->score_two += 1;
                          printf("GOAL! Team Two now %.0f – %.0f\n",
                                 state->score_one, state->score_two);
                                 celebration_timer = 3.0;
                                 scoring_team = TEAM_TWO;
                                 // Reset all players to their starting positions
                                 bool one_kicks = (scoring_team == TEAM_TWO);
                                  bool two_kicks = (scoring_team == TEAM_ONE);
                                  create_positions(state, 150, TEAM_ONE, one_kicks);
                                  create_positions(state, 750, TEAM_TWO, two_kicks);
                                            
                          // Reset ball to center
                          body_set_centroid(state->ball, (vector_t){500, 190});
                          body_set_velocity(state->ball, (vector_t){0, 0});
                          state->ball_holder = NULL;
                      } else {
                          if (state->last_touch == TEAM_ONE) {
                              place_corner_kick_for_team_two(state);
                          } else {
                              place_goal_kick_for_team_one(state);
                          }
                      }
                  }
                  // Right edge
                  else if (bc.x > 1000) {
                      bool in_right_goal = (bc.y > 180 && bc.y < 240);
                      if (in_right_goal) {
                          state->score_one += 1;
                          printf("GOAL! Team One now %.0f – %.0f\n",
                                 state->score_one, state->score_two);
                          // Reset ball to center
                          celebration_timer = 3.0; // Show for 3 seconds
                          scoring_team = TEAM_ONE;
                          // Reset all players to their starting positions
                          bool one_kicks = (scoring_team == TEAM_TWO);
                          bool two_kicks = (scoring_team == TEAM_ONE);
                          create_positions(state, 150, TEAM_ONE, one_kicks);
                          create_positions(state, 750, TEAM_TWO, two_kicks);
                          body_set_centroid(state->ball, (vector_t){500, 190});
                          body_set_velocity(state->ball, (vector_t){0, 0});
                          state->ball_holder = NULL;
                      } else {
                          if (state->last_touch == TEAM_TWO) {
                              place_corner_kick_for_team_one(state);
                          } else {
                              place_goal_kick_for_team_two(state);
                          }
                      }
                  }
                  render_scoreboard(state);
                  if (celebration_timer > 0) {
                    celebration_timer -= dt;
                    show_goal_celebration(state, scoring_team);
                }
                sdl_show();
  
              }

            return false;
              
          }
          
      }

      case GAME_OVER: {
        list_t *body_assets = asset_get_asset_list();
        for (size_t i = 0; i < list_size(body_assets); i++) {
            asset_render(list_get(body_assets, i));
        }
        
        // Then render the game over screen
        render_game_over(state);

          if (state->score_one == state->score_two && !state->in_penalties) {
              state->stage = PENALTIES;
              state->in_penalties = true;
              setup_penalty_shootout(state);
              return false;
          }
          sdl_show();
          return true;
      }

      case PENALTIES: {
          list_t *body_assets = asset_get_asset_list();
          for (size_t i = 0; i < list_size(body_assets); i++) {
              asset_render(list_get(body_assets, i));
          }

          render_scoreboard(state);

          vector_t v = body_get_velocity(state->ball);
          if (fabs(v.x) < 1e-3 && fabs(v.y) < 1e-3) {
              if (state->want_penalty_kick) {
                  double r = rand_double(0.0, 1.0);
                  bool scored = (r < PENALTY_SUCCESS_RATE);
                  if (scored) {
                    // normal kick toward goal
                    kick_ball(state, SHOOT_SPEED, 0.2);
                  } else {
                    kick_ball(state, SHOOT_SPEED, 0.7);
                  }
                  state->want_penalty_kick = false;
              }
          } else {
              scene_tick(state->scene, dt);
              vector_t bc = body_get_centroid(state->ball);
              if (bc.x < 20) {
                  if (bc.y > 180 && bc.y < 240) {
                      if (state->next_shooter_is_one) {
                        state->score_one++;
                      } else {
                        state->score_two++;
                      }
                  }
                  state->penalty_round++;
                  bool done = check_penalty_winner(state);
                  if (done) {
                      printf("Penalties complete!\n");
                      printf("Scores after penalties: %.0f – %.0f\n", state->score_one, state->score_two);
                      state->in_penalties = false;
                      state->stage = GAME_OVER;
                      state->is_printed = true;
                      return false;
                  }
                  state->next_shooter_is_one = !state->next_shooter_is_one;
                  pick_next_shooter(state);
              }
          }
          sdl_show();
          return false;
      }
  }

  return false;
}

void emscripten_free(state_t *state) {
  list_free(asset_get_asset_list());
  list_free(state->team_players);
  scene_free(state->scene);
  SDL_FreeSurface(state->surfaceMessage);
  SDL_DestroyTexture(state->Message);
  free(state->Message_rect);
  asset_cache_destroy();
  free(state);
}
