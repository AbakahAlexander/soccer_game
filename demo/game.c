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
const char *TITLE_FONT = "assets/fonts/Montserrat-Bold.ttf";
const char *GAME_FONT = "assets/fonts/Montserrat-Medium.ttf";
const char *SCORE_FONT = "assets/fonts/Montserrat-ExtraBold.ttf";
const char *PIXEL_FONT = "assets/fonts/PressStart2P-Regular.ttf";
const char *fontpath = "assets/fonts/Roboto-Regular.ttf";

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

static const double POSSESSION_RADIUS = 22.0;
static const double PASS_SPEED  = 250; 
static const double SHOOT_SPEED = 450;
static const double CATCHABLE_SPEED = 40.0; 
static const double PASS_SEARCH_RADIUS = 1000.0;
static double celebration_timer = 0.0;
const color_t PLAYER_COLOR = (color_t){0.2, 0.2, 0.3};
const color_t BALL_COLOR = (color_t){0.1, 0.9, 0.2};

// Player movement and game mechanics constants
const double TACKLE_COOLDOWN = 3.0;  // Seconds before a player can get the ball back after losing it
const double DEFENDER_RETREAT_THRESHOLD = 150.0;  // Distance at which defenders stop retreating
const double RANDOM_MOVEMENT_SPEED = 30.0;  // Speed for random movement
const double RANDOM_MOVEMENT_CHANGE_INTERVAL = 2.0;  // Seconds between random movement changes
const double INTERCEPTION_RADIUS = 30.0;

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

// Team names and sprites
const char *team_roaster[NUM_TEAMS] = {
   "BEAVER BALLERS",
   "The Avengers",
   "AFC Richmond"
};

const char *team_forward[NUM_TEAMS] = {
   "assets/players/beaver_sprite_forw.png",
   "assets/players/rlc_sprite_forw.png",
   "assets/players/ted_sprite_forw.png",
};

const char *team_opponent[NUM_TEAMS] = {
   "assets/players/beaver_sprite_opp.png",
   "assets/players/rlc_sprite_opp.png",
   "assets/players/ted_sprite_opp.png",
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
  body_t *player_body;      // Pointer to the player's body
  team_id_t team;           // Which team the player belongs to
  bool team_selected;
  double tackle_cooldown;   // Time remaining before player can tackle again
  vector_t random_movement; // Random movement vector
  double movement_timer;    // Timer for changing random movement
} player_info_t;

// Game state struct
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
  team_id_t last_touch;
  vector_t last_move;
  bool in_penalties;     
  int penalty_round;     
  int penalty_score_one; 
  int penalty_score_two; 
  bool next_shooter_is_one; 
  size_t shooter_index;    
  bool want_penalty_kick;
  team_id_t team_with_ball;
  player_info_t *last_passer;  // Add this field to track who last passed/shot
  double pass_cooldown;  
};

typedef struct state state_t;

// Helper function declarations
static double rand_double(double low, double high);
static double distance_between(vector_t player, vector_t ball);
static void update_active_players(state_t *state);
static vector_t unit(vector_t v);
static void kick_ball(state_t *state, double speed);
static void maybe_grab_ball(state_t *state);
static player_info_t *nearest_teammate_in_range(state_t *state, player_info_t *kicker);
static void pass_ball(state_t *state);
static void maybe_complete_pass(state_t *state);
static void shoot_ball(state_t *state);
static void place_corner_kick_for_team_two(state_t *state);
static void place_corner_kick_for_team_one(state_t *state);
static void place_goal_kick_for_team_two(state_t *state);
static void place_goal_kick_for_team_one(state_t *state);
void update_random_movements(state_t *state, double dt);
TTF_Font* load_font(const char* font_path, int size);
SDL_Renderer* sdl_get_renderer(void);
// Random number generator between low and high
static double rand_double(double low, double high) {
    return (high - low) * rand() / RAND_MAX + low;
}

// Create a player body
body_t *make_player(size_t w, size_t h, vector_t center) {
    list_t *shape = list_init(4, free);
    vector_t *v1 = malloc(sizeof(vector_t));
    *v1 = (vector_t){0, 0}; list_add(shape, v1);
    vector_t *v2 = malloc(sizeof(vector_t));
    *v2 = (vector_t){w, 0}; list_add(shape, v2);
    vector_t *v3 = malloc(sizeof(vector_t));
    *v3 = (vector_t){w, h}; list_add(shape, v3);
    vector_t *v4 = malloc(sizeof(vector_t));
    *v4 = (vector_t){0, h}; list_add(shape, v4);

    body_t *player = body_init(shape, 1, (color_t){0.2, 0.2, 0.3});
    body_set_centroid(player, center);
    return player;
}

// Create a team with players
void create_team(scene_t *scene, list_t *team_list, team_id_t team, const char *sprite_path) {
    int direction = (team == TEAM_ONE) ? 1 : -1;
    for (size_t i = 0; i < NUM_PLAYERS; i++) {
        double w = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
        size_t row = i / PLAYERS_PER_ROW;
        size_t col = i % PLAYERS_PER_ROW;
        double x = direction * (col * PLAYER_SPACING.x);
        double y = 150 + (PLAYER_SPACING.y * row);
        body_t *player = make_player(w, PLAYER_HEIGHT, (vector_t){x, y});
        scene_add_body(scene, player);
        asset_make_image_with_body(sprite_path, player);
        player_info_t *info = malloc(sizeof(player_info_t));
        info->player_body = player;
        info->team = team;
        info->team_selected = true;
        info->tackle_cooldown = 0.0;
        info->random_movement = (vector_t){
            (rand() % 200 - 100) / 100.0, 
            (rand() % 200 - 100) / 100.0
        };
        info->movement_timer = (rand() % 100) / 100.0 * RANDOM_MOVEMENT_CHANGE_INTERVAL;
        list_add(team_list, info);
    }
}

// Position players on the field
void create_positions(state_t *state, double start_x, team_id_t team) {
   double inital_y = 150.0;
   size_t idx = 0; 
   size_t center_players = 0;
   for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *info = list_get(state->team_players, i);
      if (info->team != team) {
         continue;
      }
      vector_t position;
      if (team == TEAM_ONE && center_players < 2) {
         position = (vector_t) {
            .x = 500,
            .y = inital_y + center_players * PLAYER_SPACING.y
         };
         center_players++;
      } else {
         size_t row = idx / PLAYERS_PER_ROW;
         size_t col = idx % PLAYERS_PER_ROW;
         position = (vector_t) {
            .x = start_x + col * PLAYER_SPACING.x,
            .y = inital_y + row * PLAYER_SPACING.y
         };
      }
      body_set_centroid(info->player_body, position);
      body_set_velocity(info->player_body, VEC_ZERO);
      idx++;
   }
}

// Create referee
body_t *create_ref(scene_t *scene) {
    body_t *ref = make_player(30, 30, (vector_t){500, 100});
    scene_add_body(scene, ref);
    asset_make_image_with_body(REF_IMG, ref);
    return ref;
}

// Team selection screen
void choose_team_screen(state_t *state) {
    // Create a semi-transparent background overlay
    SDL_Rect bg = *sdl_get_rect(0, 0, 1000, 500);
    SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 48, 0, 200); // Dark green background
    SDL_RenderFillRect(sdl_get_renderer(), &bg);
    
    // Load fonts
    TTF_Font *title_font = load_font(TITLE_FONT, 36);
    TTF_Font *subtitle_font = load_font(GAME_FONT, 24);
    TTF_Font *team_font = load_font(GAME_FONT, 28);
    TTF_Font *instruction_font = load_font(GAME_FONT, 16);
    
    // Colors
    SDL_Color white = {255, 255, 255};
    SDL_Color highlight = {255, 215, 0}; // Gold for highlights
    SDL_Color gray = {180, 180, 180};
    
    // Title
    SDL_Surface *title_surf = TTF_RenderText_Solid(title_font, "SOCCER CHAMPIONS", white);
    SDL_Texture *title_tex = sdl_get_text_texture(title_surf);
    sdl_render_image(title_tex, sdl_get_rect(300, 50, 400, 50));
    
    // Subtitle
    const char* subtitle = !state->team1_selected ? "Player 1: Select Your Team" : 
                          (!state->team2_selected ? "Player 2: Select Your Team" : "Ready to Play!");
    SDL_Surface *subtitle_surf = TTF_RenderText_Solid(subtitle_font, subtitle, highlight);
    SDL_Texture *subtitle_tex = sdl_get_text_texture(subtitle_surf);
    sdl_render_image(subtitle_tex, sdl_get_rect(300, 110, 400, 40));
    
    // Team options with selection indicators
    for (int i = 0; i < NUM_TEAMS; i++) {
        char team_text[64];
        sprintf(team_text, "[%d] %s", i+1, team_roaster[i]);
        
        // Check if this team is selected
        bool is_team1 = (state->team1_selected && state->team1 == i);
        bool is_team2 = (state->team2_selected && state->team2 == i);
        
        SDL_Color color = is_team1 ? highlight : (is_team2 ? highlight : gray);
        
        SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_text, color);
        SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
        sdl_render_image(team_tex, sdl_get_rect(350, 170 + i*60, 300, 40));
        
        SDL_FreeSurface(team_surf);
        SDL_DestroyTexture(team_tex);
    }
    
    // Display selected teams
    if (state->team1_selected) {
        char selected[64];
        sprintf(selected, "Player 1: %s", team_roaster[state->team1]);
        SDL_Surface *sel_surf = TTF_RenderText_Solid(instruction_font, selected, white);
        SDL_Texture *sel_tex = sdl_get_text_texture(sel_surf);
        sdl_render_image(sel_tex, sdl_get_rect(50, 400, 250, 30));
        SDL_FreeSurface(sel_surf);
        SDL_DestroyTexture(sel_tex);
    }
    
    if (state->team2_selected) {
        char selected[64];
        sprintf(selected, "Player 2: %s", team_roaster[state->team2]);
        SDL_Surface *sel_surf = TTF_RenderText_Solid(instruction_font, selected, white);
        SDL_Texture *sel_tex = sdl_get_text_texture(sel_surf);
        sdl_render_image(sel_tex, sdl_get_rect(700, 400, 250, 30));
        SDL_FreeSurface(sel_surf);
        SDL_DestroyTexture(sel_tex);
    }
    
    // Instructions at bottom
    SDL_Surface *instr1_surf = TTF_RenderText_Solid(instruction_font, 
        "Player 1: W,A,S,D to move, Z to pass, X to shoot", white);
    SDL_Surface *instr2_surf = TTF_RenderText_Solid(instruction_font,
        "Player 2: Arrow keys to move, M to pass, N to shoot", white);
    
    SDL_Texture *instr1_tex = sdl_get_text_texture(instr1_surf);
    SDL_Texture *instr2_tex = sdl_get_text_texture(instr2_surf);
    
    sdl_render_image(instr1_tex, sdl_get_rect(250, 350, 500, 30));
    sdl_render_image(instr2_tex, sdl_get_rect(250, 380, 500, 30));
    
    if (state->team1_selected && state->team2_selected) {
        SDL_Surface *cont_surf = TTF_RenderText_Solid(subtitle_font, "Press SPACE to Continue", highlight);
        SDL_Texture *cont_tex = sdl_get_text_texture(cont_surf);
        sdl_render_image(cont_tex, sdl_get_rect(350, 450, 300, 40));
        SDL_FreeSurface(cont_surf);
        SDL_DestroyTexture(cont_tex);
    }
    
    // Clean up
    SDL_FreeSurface(title_surf);
    SDL_FreeSurface(subtitle_surf);
    SDL_FreeSurface(instr1_surf);
    SDL_FreeSurface(instr2_surf);
    SDL_DestroyTexture(title_tex);
    SDL_DestroyTexture(subtitle_tex);
    SDL_DestroyTexture(instr1_tex);
    SDL_DestroyTexture(instr2_tex);
    TTF_CloseFont(title_font);
    TTF_CloseFont(subtitle_font);
    TTF_CloseFont(team_font);
    TTF_CloseFont(instruction_font);
}

// Handle player movement controls
void handle_team_controls(char key, key_event_type_t type, state_t *state) {
  player_info_t *target = NULL;
  if (key == 'a' || key == 'd' || key == 'w' || key == 's') {
      target = state->active_one;
  } else if (key == LEFT_ARROW || key == RIGHT_ARROW ||
             key == UP_ARROW   || key == DOWN_ARROW) {
      target = state->active_two;
  } else {
      return;
  }
  if (!target) return;

  vector_t player_vel = body_get_velocity(target->player_body);

  if (type == KEY_PRESSED) {
      switch (key) {
          case 'a':
              player_vel.x = -100;
              state->last_move = (vector_t){-1, 0};
              break;
          case 'd':
              player_vel.x =  100;
              state->last_move = (vector_t){ 1, 0};
              break;
          case 'w':
              player_vel.y =  100;
              state->last_move = (vector_t){ 0, 1};
              break;
          case 's':
              player_vel.y = -100;
              state->last_move = (vector_t){ 0,-1};
              break;

          case LEFT_ARROW:
              player_vel.x = -100;
              state->last_move = (vector_t){-1, 0};
              break;
          case RIGHT_ARROW:
              player_vel.x =  100;
              state->last_move = (vector_t){ 1, 0};
              break;
          case UP_ARROW:
              player_vel.y =  100;
              state->last_move = (vector_t){ 0, 1};
              break;
          case DOWN_ARROW:
              player_vel.y = -100;
              state->last_move = (vector_t){ 0,-1};
              break;
      }
  }
  else if (type == KEY_RELEASED) {
      switch (key) {
          case 'a':
          case 'd':
          case LEFT_ARROW:
          case RIGHT_ARROW:
              player_vel.x = 0;
              break;
          case 'w':
          case 's':
          case UP_ARROW:
          case DOWN_ARROW:
              player_vel.y = 0;
              break;
      }
  }

  body_set_velocity(target->player_body, player_vel);
}

// Calculate distance between two points
static double distance_between(vector_t player, vector_t ball) {
  vector_t dist = {player.x - ball.x, player.y - ball.y};
  return sqrt(dist.x * dist.x + dist.y * dist.y);
}

// Update which players are the active (human-controlled) players
static void update_active_players(state_t *state) {
  player_info_t *prev_one = state->active_one;
  player_info_t *prev_two = state->active_two;

  player_info_t *new_one = NULL;
  player_info_t *new_two = NULL;
  double best_one = __DBL_MAX__, best_two = __DBL_MAX__;

  vector_t ball_c = body_get_centroid(state->ball);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *info = list_get(state->team_players, i);
      double d = distance_between(ball_c,
                                  body_get_centroid(info->player_body));

      if (info->team == TEAM_ONE && d < best_one) {
          best_one = d;
          new_one = info;
      } else if (info->team == TEAM_TWO && d < best_two) {
          best_two = d;
          new_two = info;
      }
  }

  if (prev_one && prev_one != new_one) {
      body_set_velocity(prev_one->player_body, VEC_ZERO);
  }
  if (prev_two && prev_two != new_two) {
      body_set_velocity(prev_two->player_body, VEC_ZERO);
  }

  state->active_one = new_one;
  state->active_two = new_two;
}

// Normalize a vector (make it unit length)
static vector_t unit(vector_t v) {
  double n = sqrt(v.x * v.x + v.y * v.y);
  if (n < 0.001) {
    return (vector_t){1, 0};
  } else {
    return (vector_t){v.x / n, v.y / n};
  }
}

// Kick the ball
static void kick_ball(state_t *state, double speed) {
  if (!state->ball_holder) return;

  body_t *pbody = state->ball_holder->player_body;
  vector_t raw_v = body_get_velocity(pbody);
  vector_t dir;

  if (state->in_penalties) {
      // Penalty-only: always shoot "to the left," but tilt up/down if the holder was moving vertically
      double tilt = 0.0;
      if (raw_v.y > 0.001) tilt = 0.2;
      if (raw_v.y < -0.001) tilt = -0.2;
      double base_x = -1.0; 
      dir = unit((vector_t){base_x, tilt});
  }
  else if (fabs(raw_v.x) > 0.001 || fabs(raw_v.y) > 0.001) {
      // If the ball_holder is currently moving, shoot in that direction exactly
      dir = unit(raw_v);
  }
  else {
      // 1) If they have a "last_move" from holding a key, use that:
      if (fabs(state->last_move.x) > 0.001 || fabs(state->last_move.y) > 0.001) {
          dir = unit(state->last_move);
      }
      // 2) Otherwise, default to "always shoot forward for your team":
      else {
          if (state->ball_holder->team == TEAM_ONE) {
              dir = (vector_t){1, 0};
          } else {
              dir = (vector_t){-1, 0};
          }
      }
  }

  // Record last touch for goal/corner logic:
  state->last_touch = state->ball_holder->team;

  // Launch the ball:
  body_set_velocity(state->ball, (vector_t){dir.x * speed, dir.y * speed});
  vector_t bc = body_get_centroid(state->ball);
  bc.x += dir.x * POSSESSION_RADIUS;
  bc.y += dir.y * POSSESSION_RADIUS;
  body_set_centroid(state->ball, bc);

  state->ball_holder = NULL;
}

// Check if a player can grab the ball
static void maybe_grab_ball(state_t *state) {
  vector_t ball_v = body_get_velocity(state->ball);
  vector_t ball_c = body_get_centroid(state->ball);

  if (state->ball_holder) {
    player_info_t *current = state->ball_holder;
    team_id_t their_team = current->team;
    player_info_t *opponent_candidate = NULL;

    if (their_team == TEAM_ONE) {
      opponent_candidate = state->active_two;
    } else {
      opponent_candidate = state->active_one;
    }

    if (fabs(ball_v.x) > CATCHABLE_SPEED || fabs(ball_v.y) > CATCHABLE_SPEED) {
      return;
    }

    if (opponent_candidate != NULL && opponent_candidate->tackle_cooldown <= 0) {
      vector_t opp_c = body_get_centroid(opponent_candidate->player_body);
      double d = distance_between(ball_c, opp_c);

      if (d < POSSESSION_RADIUS) {
        vector_t holder_vel = body_get_velocity(current->player_body);
        
        // Set cooldown for the player who lost the ball
        current->tackle_cooldown = TACKLE_COOLDOWN;
        
        // Update team with ball
        state->team_with_ball = opponent_candidate->team;
        
        // Transfer possession to opponent
        player_info_t *old_holder = state->ball_holder;
        state->ball_holder = opponent_candidate;
        vector_t new_holder_c = body_get_centroid(opponent_candidate->player_body);
        vector_t old_c = body_get_centroid(old_holder->player_body);

        vector_t dir = (vector_t){
          old_c.x - new_holder_c.x,
          old_c.y - new_holder_c.y
        };
        dir = unit(dir); 
        vector_t pushed_pos = (vector_t){
          new_holder_c.x + dir.x * (POSSESSION_RADIUS + 5.0),
          new_holder_c.y + dir.y * (POSSESSION_RADIUS + 5.0)
        };
        body_set_centroid(old_holder->player_body, pushed_pos);

        body_set_centroid(state->ball, opp_c);
        body_set_velocity(state->ball, VEC_ZERO);
        return;  
      }
    }

    vector_t holder_c = body_get_centroid(current->player_body);
    body_set_centroid(state->ball, holder_c);
    body_set_velocity(state->ball, VEC_ZERO);
    return;
  }
  
  // No one has the ball - check active players first
  player_info_t *candidates[2] = {state->active_one, state->active_two};
  for (int k = 0; k < 2; k++) {
    player_info_t *p = candidates[k];
    if (!p || p->tackle_cooldown > 0) continue;
    
    vector_t pc = body_get_centroid(p->player_body);
    double d = distance_between(ball_c, pc);
    
    if (d < POSSESSION_RADIUS && fabs(ball_v.x) < CATCHABLE_SPEED && fabs(ball_v.y) < CATCHABLE_SPEED) {
      state->ball_holder = p;
      state->team_with_ball = p->team;
      body_set_centroid(state->ball, pc);
      body_set_velocity(state->ball, VEC_ZERO);
      return;
    }
  }
  
  // Then check other players (lower priority)
  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *p = list_get(state->team_players, i);
    if (!p || p->tackle_cooldown > 0 || p == state->active_one || p == state->active_two) continue;

    vector_t pc = body_get_centroid(p->player_body);
    double d = distance_between(ball_c, pc);

    if (d < POSSESSION_RADIUS && fabs(ball_v.x) < CATCHABLE_SPEED && fabs(ball_v.y) < CATCHABLE_SPEED) {
      state->ball_holder = p;
      state->team_with_ball = p->team;
      body_set_centroid(state->ball, pc);
      body_set_velocity(state->ball, VEC_ZERO);
      return;
    }
  }
}

// Find the nearest teammate for passing
static player_info_t *nearest_teammate_in_range(state_t *state, player_info_t *kicker) {
  player_info_t *best = NULL;
  double best_d = PASS_SEARCH_RADIUS;          

  vector_t kc = body_get_centroid(kicker->player_body);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *cand = list_get(state->team_players, i);
    if (cand == kicker || cand->team != kicker->team) {
      continue;
    }

    double d = distance_between(kc, body_get_centroid(cand->player_body));

    if (d < best_d) {
      best_d = d;
      best = cand;
    }
  }
  return best;                 
}

// Pass the ball to a teammate
static void pass_ball(state_t *state) {
    player_info_t *kicker = state->ball_holder;          
    player_info_t *target = nearest_teammate_in_range(state, kicker);
    if (!target) {
        kick_ball(state, PASS_SPEED);
        return;
    }
    state->last_passer = kicker;   // Track who passed the ball
    state->pass_cooldown = 0.5;
    state->pass_target = target;     
    state->ball_holder = NULL; 

    vector_t kc = body_get_centroid(kicker->player_body);
    vector_t tc = body_get_centroid(target->player_body);

    vector_t dir = unit((vector_t){tc.x - kc.x, tc.y - kc.y});

    body_set_centroid(state->ball,
        (vector_t){kc.x + dir.x * POSSESSION_RADIUS,
                   kc.y + dir.y * POSSESSION_RADIUS});

    body_set_velocity(state->ball,
    (vector_t){dir.x * PASS_SPEED, dir.y * PASS_SPEED});
}

// Check if a pass reaches its target
static void maybe_complete_pass(state_t *state) {
    if (!state->pass_target) return;                 

    vector_t bc = body_get_centroid(state->ball);
    vector_t tc = body_get_centroid(state->pass_target->player_body);

    if (distance_between(bc, tc) < POSSESSION_RADIUS) {
        body_set_centroid(state->ball, tc);
        body_set_velocity(state->ball, VEC_ZERO);

        state->ball_holder = state->pass_target;    
        state->pass_target = NULL;                    
    }
}

// Shoot the ball (wrapper for kick_ball with shoot speed)
static void shoot_ball(state_t *state) {
  if (!state->ball_holder) {
    printf("Cannot shoot - no ball holder\n");
    return;
  }
  
  // Store who shot the ball and their team
  state->last_passer = state->ball_holder;
  team_id_t shooting_team = state->ball_holder->team;
  
  // Set a cooldown so the same team can't immediately intercept their own shot
  state->pass_cooldown = 0.5;
  
  printf("Shooting with power: %.1f\n", SHOOT_SPEED);
  kick_ball(state, SHOOT_SPEED);
}

// Create a ball
body_t *make_ball(double outer_radius, double inner_radius, vector_t center) {
  center.y += inner_radius;
  list_t *c = list_init(BALL_NUM_POINTS, free);
  for (size_t i = 0; i < BALL_NUM_POINTS; i++) {
    double angle = 2 * M_PI * i / BALL_NUM_POINTS;
    vector_t *v = malloc(sizeof(*v));
    *v = (vector_t){center.x + inner_radius * cos(angle),
                    center.y + outer_radius * sin(angle)};
    list_add(c, v);
  }
  body_t *ball = body_init(c, 1, BALL_COLOR);
  return ball;
}

// Keep body within field boundaries
void wrap_edges(body_t *body) {
  vector_t centroid = body_get_centroid(body);
  vector_t velocity = body_get_velocity(body);
  if (centroid.x > MAX.x) {
    centroid.x = MAX.x;
    velocity.x = -velocity.x;
  } else if (centroid.x < MIN.x) {
    centroid.x = MIN.x;
    velocity.x = -velocity.x;
  } else if (centroid.y > MAX.y) {
    centroid.y = MAX.y;
    velocity.y = -velocity.y;
  } else if (centroid.y < MIN.y) {
    centroid.y = MIN.y;
    velocity.y = -velocity.y;
  }
  body_set_centroid(body, centroid);
  body_set_velocity(body, velocity);
}

// Reset a body to the center
void reset_user(body_t *body) { 
  body_set_centroid(body, RESET_POS); 
}

// Reset handler for collision
void reset_user_handler(body_t *body1, body_t *body2, vector_t axis, void *aux,
                        double force_const) {
  reset_user(body1);
}

// Move the referee to follow the action
void create_ref_movement(state_t *state) {
    if (state->referee == NULL || state->ball_holder == NULL) {
      return;
    }
    body_t *b_holder = state->ball_holder->player_body;

    vector_t holder_c = body_get_centroid(b_holder);
    vector_t holder_v = body_get_velocity(b_holder);
    double h_speed = sqrt(holder_v.x * holder_v.x + holder_v.y * holder_v.y);
    if (h_speed == 0) {
      return;
    }

    vector_t unit_v = (vector_t){holder_v.x / h_speed, holder_v.y / h_speed};
    double behind_distance = 100.0;
    vector_t ref_to_ball = {
      holder_c.x - unit_v.x * behind_distance,
      holder_c.y - unit_v.y * behind_distance
    };
    body_set_centroid(state->referee, ref_to_ball);
}

// Position teams for lineup before game starts
void team_linup(state_t *state) {
  double spacing = 50.0;
  double y_coord = (MIN.y + MAX.y) / 2.0;
  size_t total = list_size(state->team_players);
  double needed_width = total * spacing;
  double x_coord = 500.0 - needed_width / 2.0;
  for (size_t i = 0; i < total; i++) {
    player_info_t *info = list_get(state->team_players, i);
    double px = x_coord + i * spacing;
    vector_t center = {px, y_coord};
    body_set_centroid(info->player_body, center);
    body_set_velocity(info->player_body, VEC_ZERO);
  }
  body_set_centroid(state->ball, (vector_t){500, y_coord});
  vector_t ref_position = {500, y_coord - 30};
  body_set_centroid(state->referee, ref_position);
}

// Create assets for the game
void handle_create_assets(state_t *state) {
  asset_reset_asset_list();
  asset_make_image(SOCCER_FIELD_PATH, *sdl_get_rect(MIN.x, MIN.y + 50, MAX.x, MAX.y));
  asset_make_image_with_body(SOCCER_BALL, state->ball);
}

// Handle key presses during team selection
void handle_team_selection_key(state_t *state, char key, key_event_type_t type) {
    if (state->stage == TEAM_SELECTION && type == KEY_PRESSED) {
        if (!state->team1_selected) {
            if (key >= '1' && key <= '3') {
                size_t selected = key - '1';
                state->team1 = selected;
                state->team1_selected = true;
            }
        } else if (!state->team2_selected) {
             if (key >= '1' && key <= '3') {
                size_t selected = key - '1';
                state->team2 = selected;
                state->team2_selected = true;
            }
        } else if (key == SPACE_BAR) {
            if (state->team1_selected && state->team2_selected) {
                state->stage = LINE_UP;
                handle_create_assets(state);
                state->referee = create_ref(state->scene);
                state->team_players = list_init(NUM_PLAYERS * 2, free);
                create_team(state->scene, state->team_players, TEAM_ONE, team_forward[state->team1]);
                create_team(state->scene, state->team_players, TEAM_TWO, team_opponent[state->team2]);
                team_linup(state);
            }
        }
    }
}
void render_game_over(state_t *state) {
    // Create a semi-transparent overlay
    SDL_Rect overlay = *sdl_get_rect(0, 0, 1000, 500);
    SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 200); // Semi-transparent black
    SDL_RenderFillRect(sdl_get_renderer(), &overlay);
    
    TTF_Font *title_font = load_font(TITLE_FONT, 48);
    TTF_Font *result_font = load_font(SCORE_FONT, 36);
    TTF_Font *team_font = load_font(GAME_FONT, 24);
    
    SDL_Color gold = {255, 215, 0};
    SDL_Color white = {255, 255, 255};
    SDL_Color silver = {192, 192, 192};
    
    // Game over title
    SDL_Surface *title_surf = TTF_RenderText_Solid(title_font, "GAME OVER", gold);
    SDL_Texture *title_tex = sdl_get_text_texture(title_surf);
    sdl_render_image(title_tex, sdl_get_rect(350, 100, 300, 60));
    
    // Final score
    char score_text[32];
    sprintf(score_text, "Final Score: %d - %d", (int)state->score_one, (int)state->score_two);
    SDL_Surface *score_surf = TTF_RenderText_Solid(result_font, score_text, white);
    SDL_Texture *score_tex = sdl_get_text_texture(score_surf);
    sdl_render_image(score_tex, sdl_get_rect(300, 180, 400, 50));
    
    // Winner announcement
    const char* result_text;
    SDL_Color result_color;
    
    if (state->score_one > state->score_two) {
        result_text = "Winner: ";
        result_color = gold;
        
        SDL_Surface *winner_surf = TTF_RenderText_Solid(team_font, result_text, result_color);
        SDL_Texture *winner_tex = sdl_get_text_texture(winner_surf);
        sdl_render_image(winner_tex, sdl_get_rect(350, 250, 100, 40));
        
        SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team1], white);
        SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
        sdl_render_image(team_tex, sdl_get_rect(450, 250, 200, 40));
        
        SDL_FreeSurface(winner_surf);
        SDL_FreeSurface(team_surf);
        SDL_DestroyTexture(winner_tex);
        SDL_DestroyTexture(team_tex);
    } 
    else if (state->score_two > state->score_one) {
        result_text = "Winner: ";
        result_color = gold;
        
        SDL_Surface *winner_surf = TTF_RenderText_Solid(team_font, result_text, result_color);
        SDL_Texture *winner_tex = sdl_get_text_texture(winner_surf);
        sdl_render_image(winner_tex, sdl_get_rect(350, 250, 100, 40));
        
        SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team2], white);
        SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
        sdl_render_image(team_tex, sdl_get_rect(450, 250, 200, 40));
        
        SDL_FreeSurface(winner_surf);
        SDL_FreeSurface(team_surf);
        SDL_DestroyTexture(winner_tex);
        SDL_DestroyTexture(team_tex);
    } 
    else {
        result_text = "It's a draw!";
        result_color = silver;
        
        SDL_Surface *draw_surf = TTF_RenderText_Solid(team_font, result_text, result_color);
        SDL_Texture *draw_tex = sdl_get_text_texture(draw_surf);
        sdl_render_image(draw_tex, sdl_get_rect(400, 250, 200, 40));
        
        if (state->in_penalties) {
            char penalty_text[64];
            sprintf(penalty_text, "Penalties: %d - %d", 
                    state->penalty_score_one, state->penalty_score_two);
            SDL_Surface *pen_surf = TTF_RenderText_Solid(team_font, penalty_text, white);
            SDL_Texture *pen_tex = sdl_get_text_texture(pen_surf);
            sdl_render_image(pen_tex, sdl_get_rect(350, 300, 300, 40));
            SDL_FreeSurface(pen_surf);
            SDL_DestroyTexture(pen_tex);
        }
        
        SDL_FreeSurface(draw_surf);
        SDL_DestroyTexture(draw_tex);
    }
    
    // Clean up
    SDL_FreeSurface(title_surf);
    SDL_FreeSurface(score_surf);
    SDL_DestroyTexture(title_tex);
    SDL_DestroyTexture(score_tex);
    TTF_CloseFont(title_font);
    TTF_CloseFont(result_font);
    TTF_CloseFont(team_font);
}
void show_goal_celebration(state_t *state, team_id_t scoring_team) {
    // Create a semi-transparent overlay
    SDL_Rect overlay = *sdl_get_rect(0, 0, 1000, 500);
    SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 150);
    SDL_RenderFillRect(sdl_get_renderer(), &overlay);
    
    TTF_Font *goal_font = load_font(TITLE_FONT, 72);
    TTF_Font *team_font = load_font(SCORE_FONT, 36);
    
    SDL_Color gold = {255, 215, 0};
    SDL_Color white = {255, 255, 255};
    
    // GOAL! text
    SDL_Surface *goal_surf = TTF_RenderText_Solid(goal_font, "GOAL!", gold);
    SDL_Texture *goal_tex = sdl_get_text_texture(goal_surf);
    
    // Animate the GOAL! text (make it pulse/grow)
    static double scale = 1.0;
    static int direction = 1;
    scale += direction * 0.05;
    if (scale > 1.3) direction = -1;
    if (scale < 1.0) direction = 1;
    
    int width = 300 * scale;
    int height = 100 * scale;
    sdl_render_image(goal_tex, sdl_get_rect(500 - width/2, 200 - height/2, width, height));
    
    // Show which team scored
    const char* team_name = (scoring_team == TEAM_ONE) ? 
                           team_roaster[state->team1] : team_roaster[state->team2];
    
    SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_name, white);
    SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
    sdl_render_image(team_tex, sdl_get_rect(400, 280, 200, 50));
    
    // Show current score
    char score_text[32];
    sprintf(score_text, "%d - %d", (int)state->score_one, (int)state->score_two);
    SDL_Surface *score_surf = TTF_RenderText_Solid(team_font, score_text, white);
    SDL_Texture *score_tex = sdl_get_text_texture(score_surf);
    sdl_render_image(score_tex, sdl_get_rect(450, 340, 100, 50));
    
    // Clean up
    SDL_FreeSurface(goal_surf);
    SDL_FreeSurface(team_surf);
    SDL_FreeSurface(score_surf);
    SDL_DestroyTexture(goal_tex);
    SDL_DestroyTexture(team_tex);
    SDL_DestroyTexture(score_tex);
    TTF_CloseFont(goal_font);
    TTF_CloseFont(team_font);
}
// Check if a penalty shootout has a winner
bool check_penalty_winner(state_t *state) {
  int rounds_done = state->penalty_round;    
  int score_one = state->penalty_score_one;
  int score_two = state->penalty_score_two;

  if (rounds_done < 6) {
    int kicks_one = (rounds_done + 1) / 2; 
    int kicks_two = rounds_done / 2; 
    int remain_one = 3 - kicks_one;
    int remain_two = 3 - kicks_two;

    int diff = score_one - score_two;
    if (diff > remain_two) return true;
    if (-diff > remain_one) return true;

    return false;
  }

  if (rounds_done == 6) {
    if (score_one != score_two) {
      return true;
    }
    return false;
  }

  if (rounds_done > 6 && (rounds_done % 2 == 0)) {
    if (score_one != score_two) {
      return true;
    }
  }
  return false;
}

// Select the next penalty shooter
void pick_next_shooter(state_t *state) {
  size_t n = list_size(state->team_players);
  const double PENALTY_X = 500;
  const double TOTAL_HEIGHT = 300;
  const double TOP_Y = 250 - TOTAL_HEIGHT/2;
  const double SPACING = TOTAL_HEIGHT / (n - 1);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *info = list_get(state->team_players, i);
    vector_t p = body_get_centroid(info->player_body);
    p.x = PENALTY_X;
    p.y = TOP_Y + i * SPACING;
    body_set_centroid(info->player_body, p);
    body_set_velocity(info->player_body, VEC_ZERO);
  }

  size_t start = state->shooter_index + 1;
  for (size_t k = 0; k < n; k++) {
    size_t idx = (start + k) % n;
    player_info_t *cand = list_get(state->team_players, idx);
    if ((state->next_shooter_is_one && cand->team == TEAM_ONE) ||
        (!state->next_shooter_is_one && cand->team == TEAM_TWO)) {
      state->shooter_index = idx;
      break;
    }
  }

  player_info_t *shooter_info = list_get(state->team_players, state->shooter_index);
  body_t *shooter = shooter_info->player_body;

  body_set_centroid(shooter, (vector_t){130, 200});
  body_set_velocity(shooter, VEC_ZERO);

  body_set_centroid(state->ball, (vector_t){130, 200});
  body_set_velocity(state->ball, VEC_ZERO);

  if (shooter_info->team == TEAM_ONE) {
    state->active_one = shooter_info;
  } else {
    state->active_two = shooter_info;
  }

  state->ball_holder = shooter_info;
}

// Setup penalty shootout
void setup_penalty_shootout(state_t *state) {
  size_t n = list_size(state->team_players);
  const double PENALTY_X = 500;

  const double TOTAL_HEIGHT = 300; 
  const double TOP_Y = 250 - TOTAL_HEIGHT/2;
  const double SPACING = TOTAL_HEIGHT / (n - 1);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *info = list_get(state->team_players, i);
    vector_t p = body_get_centroid(info->player_body);
    p.x = PENALTY_X;
    p.y = TOP_Y + i * SPACING;
    body_set_centroid(info->player_body, p);
    body_set_velocity(info->player_body, VEC_ZERO);
  }

  state->next_shooter_is_one = true;
  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *cand = list_get(state->team_players, i);
    if (cand->team == TEAM_ONE) {
      state->shooter_index = i;
      break;
    }
  }

  {
    player_info_t *shooter_info = list_get(state->team_players, state->shooter_index);
    body_t *shooter_body = shooter_info->player_body;

    body_set_centroid(shooter_body, (vector_t){130, 200});
    body_set_velocity(shooter_body, VEC_ZERO);
  }

  body_set_centroid(state->ball, (vector_t){130, 200});
  body_set_velocity(state->ball, VEC_ZERO);

  state->penalty_round = 0;
  state->penalty_score_one = 0;
  state->penalty_score_two = 0;
}

// Set up a corner kick for team two
static void place_corner_kick_for_team_two(state_t *state) {
  vector_t bc = body_get_centroid(state->ball);
  double corner_y = (bc.y < 250 ? 0 : 450);
  vector_t corner = {50, corner_y};

  body_set_centroid(state->ball, corner);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_TWO) {
          body_set_centroid(p->player_body, corner);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_two = p; 
          break;
      }
  }

  int placed = 0;
  for (size_t i = 0; i < list_size(state->team_players) && placed < 2; i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_TWO && p != state->active_two) {
          double yy = 175 + placed * 75;
          body_set_centroid(p->player_body, (vector_t){100, yy});
          body_set_velocity(p->player_body, VEC_ZERO);
          placed++;
      }
  }
}

// Set up a corner kick for team one
static void place_corner_kick_for_team_one(state_t *state) {
  vector_t bc = body_get_centroid(state->ball);
  double corner_y = (bc.y < 250 ? 0 : 450);
  vector_t corner = {950, corner_y}; 

  body_set_centroid(state->ball, corner);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_ONE) {
          body_set_centroid(p->player_body, corner);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_one = p;
          break;
      }
  }

  int placed = 0;
  for (size_t i = 0; i < list_size(state->team_players) && placed < 2; i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_ONE && p != state->active_one) {
          double yy = 175 + placed * 75;
          body_set_centroid(p->player_body, (vector_t){850, yy});
          body_set_velocity(p->player_body, VEC_ZERO);
          placed++;
      }
  }
}

// Set up a goal kick for team two
static void place_goal_kick_for_team_two(state_t *state) {
  vector_t pen = {870, 200};
  body_set_centroid(state->ball, pen);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_TWO) {
          body_set_centroid(p->player_body, pen);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_two = p;
          break;
      }
  }

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *opp = list_get(state->team_players, i);
    if (opp->team == TEAM_ONE) {
        vector_t pcent = body_get_centroid(opp->player_body);
        if (pcent.x > pen.x) {
            pcent.x = pen.x - POSSESSION_RADIUS + 50;
            body_set_centroid(opp->player_body, pcent);
            body_set_velocity(opp->player_body, (vector_t){0, 0});
        }
    }
  }
}

// Set up a goal kick for team one
static void place_goal_kick_for_team_one(state_t *state) {
  vector_t pen = {130, 200};
  body_set_centroid(state->ball, pen);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_ONE) {
          body_set_centroid(p->player_body, pen);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_one = p;
          break;
      }
  }

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *opp = list_get(state->team_players, i);
    if (opp->team == TEAM_TWO) {
        vector_t pcent = body_get_centroid(opp->player_body);
        if (pcent.x < pen.x) {
            pcent.x = pen.x + POSSESSION_RADIUS + 50;
            body_set_centroid(opp->player_body, pcent);
            body_set_velocity(opp->player_body, (vector_t){0, 0});
        }
    }
  }
}

// Substitute a player
void sub_player(state_t *state, size_t idx, vector_t entry_pos, const char *sprite_path) {
  player_info_t *old_player = list_get(state->team_players, idx);
  body_t *old_body = old_player->player_body;
  vector_t old_centroid = body_get_centroid(old_body);
  vector_t exit_path = {old_centroid.x, MAX.y + 100};
  body_set_velocity(old_body, (vector_t){0, 100});
  body_set_centroid(old_body, exit_path);
  double w = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
  body_t *new_body = make_player(w, PLAYER_HEIGHT, old_centroid);
  scene_add_body(state->scene, new_body);
  asset_make_image_with_body(sprite_path, new_body);
  player_info_t *new_info = malloc(sizeof(player_info_t));
  new_info->player_body = new_body;
  new_info->team = old_player->team;
  new_info->team_selected = true;
  new_info->tackle_cooldown = 0.0;
  new_info->random_movement = (vector_t){
    (rand() % 200 - 100) / 100.0, 
    (rand() % 200 - 100) / 100.0
  };
  new_info->movement_timer = RANDOM_MOVEMENT_CHANGE_INTERVAL;
  list_remove(state->team_players, idx);
  list_add(state->team_players, new_info);
  free(old_player);
}

// Get a random player from a team
size_t get_rand_player(state_t *state, team_id_t team) {
  size_t total = list_size(state->team_players);
  while (1) {
    size_t i = rand() % total;
    player_info_t *info = list_get(state->team_players, i);
    if (info->team == team) {
      return i;
    }
  }
}

// Handle key events
void on_key(char key, key_event_type_t type, double held_time, state_t *state) {
  if (state->stage == TEAM_SELECTION) {
    handle_team_selection_key(state, key, type);
    return;
  }
  
  if (state->stage == LINE_UP && type == KEY_PRESSED && key == '\r') {
    state->stage = GAME_STARTED;
    state->time_elapsed = 0.0;
    body_set_centroid(state->referee, (vector_t){500, 100});
    create_positions(state, 150, TEAM_ONE);
    create_positions(state, 750, TEAM_TWO);
    return;
  }

  if (type == KEY_PRESSED || type == KEY_RELEASED) {
    handle_team_controls(key, type, state);
  }

  if (state->stage == GAME_STARTED && type == KEY_PRESSED) {
    if (!state->ball_holder) {
      return;
    }
    team_id_t team = state->ball_holder->team;
    size_t index = get_rand_player(state, team);
    vector_t entry = {50, 250};
    
    if (team == TEAM_ONE) {
      if (key == 'z') {
        pass_ball(state);
      } else if (key == 'x') {
        shoot_ball(state);
      } else if (key == 'q') {
        sub_player(state, index, entry, team_forward[state->team1]);
      }
    } else {
      if (key == 'm') {
        pass_ball(state);
      } else if (key == 'n') {
        shoot_ball(state);
      } else if (key == 'b') {
        sub_player(state, index, entry, team_opponent[state->team2]);
      }
    }
    return;
  }

  if (state->stage == PENALTIES && type == KEY_PRESSED) {
    if (state->next_shooter_is_one && key == 'x') {
      state->want_penalty_kick = true;
    } else if (!state->next_shooter_is_one && key == 'n') {
      state->want_penalty_kick = true;
    }
    return;
  }
}

// Update random movements for non-active players
void update_random_movements(state_t *state, double dt) {
  team_id_t defending_team = (state->team_with_ball == TEAM_ONE) ? TEAM_TWO : TEAM_ONE;
  team_id_t offensive_team = state->team_with_ball;
  
  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *info = list_get(state->team_players, i);
    
    // Skip the active players controlled by humans
    if ((info->team == TEAM_ONE && info == state->active_one) || 
        (info->team == TEAM_TWO && info == state->active_two)) {
      continue;
    }
    
    // Skip the ball holder - they're controlled separately
    if (info == state->ball_holder) {
      continue;
    }
    
    // Update tackle cooldown
    if (info->tackle_cooldown > 0) {
      info->tackle_cooldown -= dt;
      if (info->tackle_cooldown < 0) {
        info->tackle_cooldown = 0;
      }
    }
    
    // Update movement timer and potentially change direction
    info->movement_timer -= dt;
    if (info->movement_timer <= 0) {
      // Generate new random movement
      info->random_movement = (vector_t){
        (rand() % 200 - 100) / 100.0, 
        (rand() % 200 - 100) / 100.0
      };
      
      // For defending team, add a retreat component
      if (info->team == defending_team) {
        vector_t player_pos = body_get_centroid(info->player_body);
        
        // Determine retreat direction based on team
        double retreat_direction = (info->team == TEAM_ONE) ? -1.0 : 1.0;
        
        // Calculate distance to own goal
        double goal_x = (info->team == TEAM_ONE) ? 50 : 950;
        double dist_to_goal = fabs(player_pos.x - goal_x);
        
        // Only retreat if not too close to own goal
        if (dist_to_goal > DEFENDER_RETREAT_THRESHOLD) {
          info->random_movement.x += retreat_direction * 0.8;  // Strong tendency to retreat
        }
      }
      // For offensive team players without the ball, favor moving toward opponent's goal
      else if (info->team == offensive_team) {
        // Determine attack direction based on team
        double attack_direction = (info->team == TEAM_ONE) ? 1.0 : -1.0;
        
        // Add a bias toward the opponent's goal
        info->random_movement.x += attack_direction * 0.6;  // Medium tendency to attack
        
        // Also slightly favor moving up/down the field randomly for better positioning
        info->random_movement.y += (rand() % 200 - 100) / 100.0 * 0.3;
      }
      
      // Normalize the random movement vector
      double magnitude = sqrt(info->random_movement.x * info->random_movement.x + 
                            info->random_movement.y * info->random_movement.y);
      if (magnitude > 0.001) {
        info->random_movement.x /= magnitude;
        info->random_movement.y /= magnitude;
      }
      
      // Reset timer
      info->movement_timer = RANDOM_MOVEMENT_CHANGE_INTERVAL;
    }
    
    // Apply the random movement
    body_set_velocity(info->player_body, (vector_t){
      info->random_movement.x * RANDOM_MOVEMENT_SPEED,
      info->random_movement.y * RANDOM_MOVEMENT_SPEED
    });
    
    // Keep players within field boundaries
    vector_t pos = body_get_centroid(info->player_body);
    bool need_position_update = false;
    
    if (pos.x < 20) {
      pos.x = 20;
      need_position_update = true;
    } else if (pos.x > 980) {
      pos.x = 980;
      need_position_update = true;
    }
    
    if (pos.y < 60) {
      pos.y = 60;
      need_position_update = true;
    } else if (pos.y > 440) {
      pos.y = 440;
      need_position_update = true;
    }
    
    if (need_position_update) {
      body_set_centroid(info->player_body, pos);
    }
  }
}
static void check_for_interceptions(state_t *state, double dt) {
    // Decrease the pass cooldown timer
    if (state->pass_cooldown > 0) {
        state->pass_cooldown -= dt;
        if (state->pass_cooldown <= 0) {
            state->pass_cooldown = 0;
            state->last_passer = NULL;  // Clear the last passer after cooldown
        }
    }

    // Only check for interceptions if the ball is moving and not possessed
    if (state->ball_holder != NULL || state->pass_target != NULL) {
        return;
    }
    
    vector_t ball_v = body_get_velocity(state->ball);
    vector_t ball_c = body_get_centroid(state->ball);
    double ball_speed = sqrt(ball_v.x * ball_v.x + ball_v.y * ball_v.y);
    
    // Only check for interceptions if ball is moving fast enough
    if (ball_speed < PASS_SPEED * 0.5) {
        return;
    }
    
    // Get the team that last had possession
    team_id_t last_team = (state->last_passer != NULL) ? state->last_passer->team : -1;
    
    // Check active players first (higher chance to intercept)
    player_info_t *candidates[2] = {state->active_one, state->active_two};
    for (int k = 0; k < 2; k++) {
        player_info_t *p = candidates[k];
        // Skip if player is null, on cooldown, or from the team that just shot/passed
        if (!p || p->tackle_cooldown > 0 || p->team == last_team) continue;
        
        vector_t pc = body_get_centroid(p->player_body);
        double d = distance_between(ball_c, pc);
        
        if (d < INTERCEPTION_RADIUS) {
            // Active player has intercepted the ball!
            state->ball_holder = p;
            state->team_with_ball = p->team;
            state->pass_target = NULL;  // Cancel any ongoing pass
            
            // Slightly adjust ball position to player's position
            body_set_centroid(state->ball, pc);
            body_set_velocity(state->ball, VEC_ZERO);
            
            printf("Ball intercepted by %s!\n", 
                   p->team == TEAM_ONE ? team_roaster[state->team1] : team_roaster[state->team2]);
            
            return;
        }
    }
    
    // Then check other players (lower probability of interception)
    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *p = list_get(state->team_players, i);
        // Skip if player is null, on cooldown, is active player, or from the team that just shot/passed
        if (!p || p->tackle_cooldown > 0 || p == state->active_one || 
            p == state->active_two || p->team == last_team) continue;
        
        vector_t pc = body_get_centroid(p->player_body);
        double d = distance_between(ball_c, pc);
        
        // Non-active players have a smaller chance to intercept
        if (d < INTERCEPTION_RADIUS * 0.7) {
            // Random chance for successful interception (30% chance)
            if (rand() % 100 < 30) {
                // Player has intercepted the ball!
                state->ball_holder = p;
                state->team_with_ball = p->team;
                state->pass_target = NULL;  // Cancel any ongoing pass
                
                // Slightly adjust ball position to player's position
                body_set_centroid(state->ball, pc);
                body_set_velocity(state->ball, VEC_ZERO);
                
                printf("Ball intercepted by %s player!\n", 
                       p->team == TEAM_ONE ? team_roaster[state->team1] : team_roaster[state->team2]);
                
                return;
            }
        }
    }
}
// Render text
SDL_Texture *render_text(SDL_Surface *surfaceMessage, SDL_Rect *Message_rect) {
  SDL_Texture *Message = sdl_get_text_texture(surfaceMessage);

  Message_rect->x = 450;
  Message_rect->y = 0;
  Message_rect->w = 100;
  Message_rect->h = 50;

  return Message;
}
TTF_Font* load_font(const char* font_path, int size) {
    TTF_Font* font = TTF_OpenFont(font_path, size);
    if (!font) {
        printf("Error loading font: %s\n", TTF_GetError());
        // Fallback to your current font
        return TTF_OpenFont(fontpath, size);
    }
    return font;
}
void render_scoreboard(state_t *state) {
    // Create a semi-transparent overlay for the scoreboard
    SDL_Rect score_bg = *sdl_get_rect(400, 0, 200, 50);
    SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 128); // Semi-transparent black
    SDL_RenderFillRect(sdl_get_renderer(), &score_bg);
    
    // Load fonts
    TTF_Font *timer_font = load_font(GAME_FONT, 20);
    TTF_Font *score_font = load_font(SCORE_FONT, 32);
    TTF_Font *team_font = load_font(GAME_FONT, 18);
    
    // Define colors
    SDL_Color white = {255, 255, 255};
    SDL_Color team1_color = {30, 144, 255}; // Blue
    SDL_Color team2_color = {220, 20, 60};  // Red
    
    // Render timer
    char timer_text[32];
    sprintf(timer_text, "%02d:%02d", (int)state->time_elapsed / 60, (int)state->time_elapsed % 60);
    SDL_Surface *timer_surf = TTF_RenderText_Solid(timer_font, timer_text, white);
    SDL_Texture *timer_tex = sdl_get_text_texture(timer_surf);
    sdl_render_image(timer_tex, sdl_get_rect(450, 5, 100, 30));
    
    // Render team names and scores
    char score_text[16];
    sprintf(score_text, "%d - %d", (int)state->score_one, (int)state->score_two);
    
    SDL_Surface *score_surf = TTF_RenderText_Solid(score_font, score_text, white);
    SDL_Texture *score_tex = sdl_get_text_texture(score_surf);
    sdl_render_image(score_tex, sdl_get_rect(450, 25, 100, 40));
    
    // Team names (shortened for display)
    SDL_Surface *team1_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team1], team1_color);
    SDL_Surface *team2_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team2], team2_color);
    
    SDL_Texture *team1_tex = sdl_get_text_texture(team1_surf);
    SDL_Texture *team2_tex = sdl_get_text_texture(team2_surf);
    
    sdl_render_image(team1_tex, sdl_get_rect(330, 30, 120, 25));
    sdl_render_image(team2_tex, sdl_get_rect(550, 30, 120, 25));
    
    // Clean up
    SDL_FreeSurface(timer_surf);
    SDL_FreeSurface(score_surf);
    SDL_FreeSurface(team1_surf);
    SDL_FreeSurface(team2_surf);
    SDL_DestroyTexture(timer_tex);
    SDL_DestroyTexture(score_tex);
    SDL_DestroyTexture(team1_tex);
    SDL_DestroyTexture(team2_tex);
    TTF_CloseFont(timer_font);
    TTF_CloseFont(score_font);
    TTF_CloseFont(team_font);
}
// Initialize the game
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
  state->last_passer = NULL;
  state->pass_cooldown = 0.0;
  state->active_one = NULL;
  state->active_two = NULL;
  state->ball_holder = NULL;
  state->pass_target = NULL;
  state->referee = NULL;
  state->team_with_ball = TEAM_ONE;
  state->free_kick_timer = 0.0;

  state->is_printed = false;
  state->game_over = false;

  state->in_penalties = false;
  state->penalty_round = 0;
  state->penalty_score_one = 0;
  state->penalty_score_two = 0;
  state->next_shooter_is_one = true;
  state->shooter_index = 0; 
  
  state->want_penalty_kick = false;

  state->last_move = (vector_t){0, 0};

  state->last_touch = TEAM_ONE;

  state->Message_rect = malloc(sizeof(SDL_Rect));
  
  // Initialize team selection state
  state->team1_selected = false;
  state->team2_selected = false;
  
  // Initialize team_players to NULL - we'll create it when teams are selected
  state->team_players = NULL;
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
              if (state->time_elapsed >= 60.0) {
                  state->game_over = true;
                  state->stage = GAME_OVER;
                  // You could print final scores here if desired:
                  printf("Time's up! Final: %.0f – %.0f\n",
                         state->score_one, state->score_two);
                  return false;
              }
              update_active_players(state);
              update_random_movements(state, dt);
              maybe_grab_ball(state);
              check_for_interceptions(state, dt);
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
              } 
              else {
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
                    printf("GOAL! Team Two now %.0f – %.0f\n", state->score_one, state->score_two);
                    celebration_timer = 3.0; // Show for 3 seconds
                    scoring_team = TEAM_TWO;
                    // Reset all players to their starting positions
                    create_positions(state, 150, TEAM_ONE);
                    create_positions(state, 750, TEAM_TWO);
                    
                    // Place the ball at center
                    body_set_centroid(state->ball, (vector_t){500, 250});
                    body_set_velocity(state->ball, (vector_t){0, 0});
                    state->ball_holder = NULL;
                    
                    // Find a team one player (team who got scored on) to give the ball to
                    for (size_t i = 0; i < list_size(state->team_players); i++) {
                        player_info_t *p = list_get(state->team_players, i);
                        if (p->team == TEAM_ONE && p == state->active_one) {
                            // Move the active player to center to receive the ball
                            body_set_centroid(p->player_body, (vector_t){500, 250});
                            body_set_velocity(p->player_body, VEC_ZERO);
                            state->ball_holder = p;
                            state->team_with_ball = TEAM_ONE;
                            break;
                        }
                    }
                    
                    // If no active player was found, use any player from team one
                    if (!state->ball_holder) {
                        for (size_t i = 0; i < list_size(state->team_players); i++) {
                            player_info_t *p = list_get(state->team_players, i);
                            if (p->team == TEAM_ONE) {
                                body_set_centroid(p->player_body, (vector_t){500, 250});
                                body_set_velocity(p->player_body, VEC_ZERO);
                                state->ball_holder = p;
                                state->team_with_ball = TEAM_ONE;
                                break;
                            }
                        }
                    }
                }
                  else {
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
                    printf("GOAL! Team One now %.0f – %.0f\n", state->score_one, state->score_two);
                    celebration_timer = 3.0; // Show for 3 seconds
                    scoring_team = TEAM_ONE;
                    // Reset all players to their starting positions
                    create_positions(state, 150, TEAM_ONE);
                    create_positions(state, 750, TEAM_TWO);
                    
                    // Place the ball at center
                    body_set_centroid(state->ball, (vector_t){500, 250});
                    body_set_velocity(state->ball, (vector_t){0, 0});
                    state->ball_holder = NULL;
                    
                    // Find a team two player (team who got scored on) to give the ball to
                    for (size_t i = 0; i < list_size(state->team_players); i++) {
                        player_info_t *p = list_get(state->team_players, i);
                        if (p->team == TEAM_TWO && p == state->active_two) {
                            // Move the active player to center to receive the ball
                            body_set_centroid(p->player_body, (vector_t){500, 250});
                            body_set_velocity(p->player_body, VEC_ZERO);
                            state->ball_holder = p;
                            state->team_with_ball = TEAM_TWO;
                            break;
                        }
                    }
                    
                    // If no active player was found, use any player from team two
                    if (!state->ball_holder) {
                        for (size_t i = 0; i < list_size(state->team_players); i++) {
                            player_info_t *p = list_get(state->team_players, i);
                            if (p->team == TEAM_TWO) {
                                body_set_centroid(p->player_body, (vector_t){500, 250});
                                body_set_velocity(p->player_body, VEC_ZERO);
                                state->ball_holder = p;
                                state->team_with_ball = TEAM_TWO;
                                break;
                            }
                        }
                    }
                }
                  else {
                      if (state->last_touch == TEAM_TWO) {
                          place_corner_kick_for_team_one(state);
                      } else {
                          place_goal_kick_for_team_two(state);
                      }
                  }
              }

              // --- 5) Draw timer + scores each frame ---
              render_scoreboard(state);

              // Show goal celebration animation when a goal is scored
              if (celebration_timer > 0) {
                  celebration_timer -= dt;
                  show_goal_celebration(state, scoring_team);
              }
              sdl_show();
          }
          return false;
      }

      case GAME_OVER: {
          list_t *body_assets = asset_get_asset_list();
          for (size_t i = 0; i < list_size(body_assets); i++) {
              asset_render(list_get(body_assets, i));
          }
          
          // Then render the game over screen
          render_game_over(state);
          
          if (!state->is_printed) {
              printf("Score one: %.0f\n", state->score_one);
              printf("Score two: %.0f\n", state->score_two);
              state->is_printed = true;
          }
          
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

          {
              TTF_Font *Sans3 = TTF_OpenFont(fontpath, 24);
              SDL_Color black3 = {0, 0, 0};
              char text[64];
              sprintf(text, "PEN: %d - %d",
                      state->penalty_score_one, state->penalty_score_two);
              SDL_Surface *surf = TTF_RenderText_Solid(Sans3, text, black3);
              SDL_Texture *tex = render_text(surf, state->Message_rect);
              sdl_render_image(tex, state->Message_rect);
          }

          vector_t v = body_get_velocity(state->ball);
          if (fabs(v.x) < 1e-3 && fabs(v.y) < 1e-3) {
              if (state->want_penalty_kick) {
                  kick_ball(state, SHOOT_SPEED);
                  state->want_penalty_kick = false;
              }
          } else {
              scene_tick(state->scene, dt);
              vector_t bc = body_get_centroid(state->ball);
              if (bc.x < 20) {
                  if (bc.y > 0 && bc.y < 500) {
                      if (state->next_shooter_is_one) {
                          state->penalty_score_one++;
                      } else {
                          state->penalty_score_two++;
                      }
                  }
                  state->penalty_round++;
                  bool done = check_penalty_winner(state);
                  if (done) {
                      state->in_penalties = false;
                      state->stage = GAME_OVER;
                      state->is_printed = false;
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
}

void emscripten_free(state_t *state) {
  // Free each player info
  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *info = list_get(state->team_players, i);
      free(info);
  }
  
  list_free(asset_get_asset_list());
  list_free(state->team_players);
  scene_free(state->scene);
  
  if (state->surfaceMessage) {
      SDL_FreeSurface(state->surfaceMessage);
  }
  if (state->Message) {
      SDL_DestroyTexture(state->Message);
  }
  free(state->Message_rect);
  asset_cache_destroy();
  free(state);
}
