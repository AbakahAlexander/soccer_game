#include <stdio.h>
#include "sdl_wrapper.h"
#include "asset.h"


void create_bg_overlay(double height, double width, double x, double y){
   SDL_Rect bg = *sdl_get_rect(x, y, width, height);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 48, 0, 200); // Dark green background
  SDL_RenderFillRect(sdl_get_renderer(), &bg);
}

// Team selection screen
void choose_team_screen(state_t *state) {
  asset_reset_asset_list();
  create_bg_overlay(500,1000,0,0);

  // Title
   SDL_Rect title_box = *sdl_get_rect(300, 50, 400, 50);
    asset_make_text(FONT_PATH, title_box, "CALTECH SUNDAY LEAGUE", WHITE);
  
  // Subtitle
  const char* subtitle = !state->team1_selected ? "Player 1: Select Your Team" :
                            (!state->team2_selected ? "Player 2: Select Your Team" : "Ready to Play!");
    SDL_Rect subtitle_box = *sdl_get_rect(300, 110, 400, 40);
    asset_make_text(FONT_PATH, subtitle_box, subtitle, GOLD);
  
  // Team options with selection indicators12
  for (int i = 0; i < NUM_TEAMS; i++) {
      char team_text[64];
      sprintf(team_text, "[%d] %s", i+1, team_roaster[i]);
      
      // Check if this team is selected
      bool is_team1 = state->team1_selected && state->team1 == i;
      bool is_team2 = state->team2_selected && state->team2 == i;
      
      color_t color = (is_team1 || is_team2) ? GOLD : GRAY;
      SDL_Rect team_box = *sdl_get_rect(350, 170 + i * 60, 300, 40);
      asset_render_direct_text(FONT_PATH, team_box, team_text, color);
  }
  
  // Display selected teams
  if (state->team1_selected) {
      char selected[64];
      sprintf(selected, "Player 1: %s", team_roaster[state->team1]);
      SDL_Rect sel_box1 = *sdl_get_rect(50, 400, 250, 30);
      asset_make_text(FONT_PATH, sel_box1, selected, WHITE);
  }
  
  if (state->team2_selected) {
      char selected[64];
      sprintf(selected, "Player 2: %s", team_roaster[state->team2]);
      SDL_Rect sel_box2 = *sdl_get_rect(700, 400, 250, 30);
      asset_make_text(FONT_PATH, sel_box2, selected, WHITE);
  }
  
  // Instructions at bottom
    SDL_Rect instr1_box = *sdl_get_rect(250, 350, 500, 30);
    SDL_Rect instr2_box = *sdl_get_rect(250, 380, 500, 30);
    asset_make_text(FONT_PATH, instr1_box, "Player 1: W,A,S,D to move, Z to pass, X to shoot", WHITE);
    asset_make_text(FONT_PATH, instr2_box, "Player 2: Arrow keys to move, M to pass, N to shoot", WHITE);

    if (state->team1_selected && state->team2_selected) {
        SDL_Rect cont_box = *sdl_get_rect(350, 450, 300, 40);
        asset_make_text(FONT_PATH, cont_box, "Press SPACE to Continue", GOLD);
    }
}

void render_game_over(state_t *state) {
    // Create a semi-transparent overlay
    // create_bg_overlay();

    // Game Over title
    SDL_Rect title_box = *sdl_get_rect(350, 100, 300, 60);
    asset_make_text(FONT_PATH, title_box, "GAME OVER", GOLD);

    // Final score
    char score_text[32];
    sprintf(score_text, "Final Score: %d - %d", (int)state->score_one, (int)state->score_two);
    SDL_Rect score_box = *sdl_get_rect(300, 180, 400, 50);
    asset_render_direct_text(FONT_PATH, score_box, score_text, WHITE);

    // Winner / Draw logic
    if (state->score_one > state->score_two) {
        // Winner: team1
        SDL_Rect label_box = *sdl_get_rect(350, 250, 100, 40);
        SDL_Rect team_box = *sdl_get_rect(450, 250, 200, 40);
        asset_make_text(FONT_PATH, label_box, "Winner: ", GOLD);
        asset_make_text(FONT_PATH, team_box, team_roaster[state->team1], WHITE);
    } else if (state->score_two > state->score_one) {
        // Winner: team2
        SDL_Rect label_box = *sdl_get_rect(350, 250, 100, 40);
        SDL_Rect team_box = *sdl_get_rect(450, 250, 200, 40);
        asset_make_text(FONT_PATH, label_box, "Winner: ", GOLD);
        asset_make_text(FONT_PATH, team_box, team_roaster[state->team2], WHITE);
    } else {
        // Draw
        SDL_Rect draw_box = *sdl_get_rect(400, 250, 200, 40);
        asset_make_text(FONT_PATH, draw_box, "It's a draw!", GRAY);
           if(state->in_penalties){
 char penalty_text[64];
            sprintf(penalty_text, "Penalties: %f - %f", state->score_one, state->score_two);
            SDL_Rect pen_box = *sdl_get_rect(350, 300, 300, 40);
            asset_make_text(FONT_PATH, pen_box, penalty_text, WHITE);
           }
           
    }
    // asset_reset_asset_list();
}


void show_goal_celebration(state_t *state, team_id_t scoring_team) {
    // Create a semi-transparent overlay
    create_bg_overlay(500,1000,0,0);

    // Colors

    // Pulse animation scale
    static double scale = 1.0;
    static int direction = 1;
    scale += direction * 0.05;
    if (scale > 1.3) direction = -1;
    if (scale < 1.0) direction = 1;

    int width = 300 * scale;
    int height = 100 * scale;
    SDL_Rect goal_rect = *sdl_get_rect(500 - width / 2, 200 - height / 2, width, height);
    asset_render_direct_text(FONT_PATH, goal_rect, "GOAL!", GOLD);

    // Team that scored
    const char* team_name = (scoring_team == TEAM_ONE) ? 
                             team_roaster[state->team1] : 
                             team_roaster[state->team2];
    SDL_Rect team_box = *sdl_get_rect(400, 280, 200, 50);
    asset_render_direct_text(FONT_PATH, team_box, team_name, WHITE);

    // Score display
    char score_text[32];
    sprintf(score_text, "%d - %d", (int)state->score_one, (int)state->score_two);
    SDL_Rect score_box = *sdl_get_rect(450, 340, 100, 50);
    asset_render_direct_text(FONT_PATH, score_box, score_text, WHITE);
}


void render_scoreboard(state_t *state) {
  // Create a semi-transparent overlay for the scoreboard
  create_bg_overlay(50,170,400,0);
  
  // Render timer
  char timer_text[32];
    sprintf(timer_text, "%02d:%02d", (int)(state->time_elapsed / 60), (int)fmod(state->time_elapsed , 60));
    SDL_Rect timer_box = *sdl_get_rect(450, 5, 70, 25);
    asset_render_direct_text(FONT_PATH, timer_box, timer_text, WHITE);
  
  // Render team names and scores
 char score_text[16];
    sprintf(score_text, "%d - %d", (int)state->score_one, (int)state->score_two);
    SDL_Rect score_box = *sdl_get_rect(450, 20, 70, 35);
    asset_render_direct_text(FONT_PATH, score_box, score_text, WHITE);
  
  // Team names (shortened for display)
    SDL_Rect team1_box = *sdl_get_rect(220, 30, 120, 25);
    SDL_Rect team2_box = *sdl_get_rect(600, 30, 120, 25);
    asset_make_text(FONT_PATH, team1_box, team_roaster[state->team1], BLUE);
    asset_make_text(FONT_PATH, team2_box, team_roaster[state->team2], RED);
}