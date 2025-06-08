#include <stdio.h>
#include "sdl_wrapper.h"
#include "asset.h"

TTF_Font* load_font(int size) {
 return TTF_OpenFont(FONT_PATH, size);
}

// Team selection screen
void choose_team_screen(state_t *state) {
  // Create a semi-transparent background overlay
  SDL_Rect bg = *sdl_get_rect(0, 0, 1000, 500);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 48, 0, 200); // Dark green background
  SDL_RenderFillRect(sdl_get_renderer(), &bg);
  
  // Load fonts
  TTF_Font *title_font = load_font(36);
  TTF_Font *subtitle_font = load_font(24);
  TTF_Font *team_font = load_font(28);
  TTF_Font *instruction_font = load_font(16);
  
  // Colors
  SDL_Color white = {255, 255, 255};
  SDL_Color highlight = {255, 215, 0}; // Gold for highlights
  SDL_Color gray = {180, 180, 180};
  
  // Title
  SDL_Surface *title_surf = TTF_RenderText_Solid(title_font, "CALTECH SUNDAY LEAGUE", white);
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

void render_game_over(state_t *state) {
  // Create a semi-transparent overlay
  SDL_Rect overlay = *sdl_get_rect(0, 0, 1000, 500);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 200); // Semi-transparent black
  SDL_RenderFillRect(sdl_get_renderer(), &overlay);
  
  TTF_Font *title_font = load_font(48);
  TTF_Font *result_font = load_font(36);
  TTF_Font *team_font = load_font(24);
  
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
                  state->score_one, state->score_two);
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
  
  TTF_Font *goal_font = load_font(72);
  TTF_Font *team_font = load_font(36);
  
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

void render_scoreboard(state_t *state) {
  // Create a semi-transparent overlay for the scoreboard
  SDL_Rect score_bg = *sdl_get_rect(400, 0, 200, 50);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 128); // Semi-transparent black
  SDL_RenderFillRect(sdl_get_renderer(), &score_bg);
  
  // Load fonts
  TTF_Font *timer_font = load_font(20);
  TTF_Font *score_font = load_font(32);
  TTF_Font *team_font = load_font(18);
  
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

SDL_Texture *render_text(SDL_Surface *surfaceMessage, SDL_Rect *Message_rect) {
  SDL_Texture *Message = sdl_get_text_texture(surfaceMessage);

  Message_rect->x = 450;
  Message_rect->y = 0;
  Message_rect->w = 100;
  Message_rect->h = 50;

  return Message;
}