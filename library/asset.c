#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>
#include <stdio.h>
#include <assert.h>
#include "asset.h"
#include "asset_cache.h"
#include "color.h"
#include "sdl_wrapper.h"

static list_t *ASSET_LIST = NULL;
const size_t INIT_CAPACITY = 5;

typedef struct asset {
  asset_type_t type;
  SDL_Rect bounding_box;
} asset_t;

typedef struct text_asset {
  asset_t base;
  TTF_Font *font;
  const char *text;
  color_t color;
} text_asset_t;

typedef struct image_asset {
  asset_t base;
  SDL_Texture *texture;
  body_t *body;
} image_asset_t;
typedef struct audio_asset {
  asset_t base;
  Mix_Music *music;
  Mix_Chunk *chunk;
  bool is_background;
} audio_asset_t;

/**
 * Allocates memory for an asset with the given parameters.
 *
 * @param ty the type of the asset
 * @param bounding_box the bounding box containing the location and dimensions
 * of the asset when it is rendered
 * @return a pointer to the newly allocated asset
 */
static asset_t *asset_init(asset_type_t ty, SDL_Rect bounding_box) {
  // This is a fancy way of malloc'ing space for an `image_asset_t` if `ty` is
  // ASSET_IMAGE, and `text_asset_t` otherwise.
  if (ASSET_LIST == NULL) {
    ASSET_LIST = list_init(INIT_CAPACITY, (free_func_t)asset_destroy);
  }
 asset_t *new = NULL;

if (ty == ASSET_IMAGE) {
    new = malloc(sizeof(image_asset_t));
} else if (ty == ASSET_TEXT) {
    new = malloc(sizeof(text_asset_t));
} else if (ty == ASSET_AUDIO ) {
    new = malloc(sizeof(audio_asset_t));
} else {
    new = malloc(sizeof(asset_t));
}
  assert(new);
  new->type = ty;
  new->bounding_box = bounding_box;
  return new;
}

void asset_make_image_with_body(const char *filepath, body_t *body) {
  // This is an arbitrary sdl rect.
  SDL_Rect *box = sdl_get_rect(10, 10, 10, 10);
  image_asset_t *asset = (image_asset_t *)asset_init(ASSET_IMAGE, *box);
  asset->texture = asset_cache_obj_get_or_create(ASSET_IMAGE, filepath);
  asset->body = body;
  list_add(ASSET_LIST, &asset->base);
}

void asset_make_image(const char *filepath, SDL_Rect bounding_box) {
  image_asset_t *asset = (image_asset_t *)asset_init(ASSET_IMAGE, bounding_box);
  asset->texture = asset_cache_obj_get_or_create(ASSET_IMAGE, filepath);
  asset->body = NULL;
  list_add(ASSET_LIST, &asset->base);
}

void asset_make_audio(const char *path, ssize_t replay){
  // This is a dummy box as audio don't need a box
   SDL_Rect *box = sdl_get_rect(0, 0, 0, 0);
  audio_asset_t *asset = (audio_asset_t *)asset_init(ASSET_AUDIO, *box);
    asset->music = Mix_LoadMUS(path);
    if (!asset->music) {
    printf("Load music Error: %s\n", Mix_GetError());
    return;
  }
  if (Mix_PlayMusic(asset->music, replay) == -1) {
    printf("Play music error: %s\n", Mix_GetError());
    Mix_FreeMusic(asset->music);
    return;
  }
  list_add(ASSET_LIST, &asset->base);
}

void asset_make_sound_chunks(const char *path) {
    SDL_Rect *box = sdl_get_rect(0, 0, 0, 0);
    audio_asset_t *asset = (audio_asset_t *)asset_init(ASSET_AUDIO, *box);
    
    asset->chunk = Mix_LoadWAV(path);
    if (!asset->chunk) {
        printf("Can't load the sound");
        free(asset);
        return;
    }
    
    // Play on first available channel, once
    int channel = Mix_PlayChannel(-1, asset->chunk, 0);
    if (channel == -1) {
        printf("Error with channels");
        Mix_FreeChunk(asset->chunk);
        free(asset);
        return;
    }
    
    list_add(ASSET_LIST, &asset->base);
}

void asset_free_audio(Mix_Music *music) {
    if (music) {
        Mix_HaltMusic(); 
        Mix_FreeMusic(music);
    }
}

void asset_make_text(const char *filepath, SDL_Rect bounding_box,
                     const char *text, color_t color) {
  text_asset_t *asset = (text_asset_t *)asset_init(ASSET_TEXT, bounding_box);
  asset->font = asset_cache_obj_get_or_create(ASSET_TEXT, filepath);
  asset->text = strdup(text);
  asset->color = color;
  list_add(ASSET_LIST, &asset->base);
}

void asset_reset_asset_list() {
  if (ASSET_LIST != NULL) {
    list_free(ASSET_LIST);
  }
  ASSET_LIST = list_init(INIT_CAPACITY, (free_func_t)asset_destroy);
}

list_t *asset_get_asset_list() { return ASSET_LIST; }

void asset_remove_body(body_t *body) {
  for (size_t i = 0; i < list_size(ASSET_LIST); i++) {
    image_asset_t *asset = (image_asset_t *)list_get(ASSET_LIST, i);
    if (asset->base.type == ASSET_IMAGE && body == asset->body) {
      list_remove(ASSET_LIST, i);
      asset_destroy(&asset->base);
    }
  }
}
SDL_Color color_to_sdl_color(color_t color) {
  SDL_Color sdl_color = {.r = color.red * 255,
                         .g = color.green * 255,
                         .b = color.blue * 255,
                         .a = 255};
  return sdl_color;
}

void asset_render(asset_t *asset) {
  if (asset->type == ASSET_IMAGE) {
    image_asset_t *img = (image_asset_t *)asset;
    if (img->body) {
      SDL_Rect box = sdl_get_body_bounding_box(img->body);
      sdl_render_image(img->texture, &box);
    } else {
      sdl_render_image(img->texture, &img->base.bounding_box);
    }
  }
  if (asset->type == ASSET_TEXT) {
    text_asset_t *txt = (text_asset_t *)asset;
    SDL_Surface *surf_msg = TTF_RenderText_Solid(
        txt->font, txt->text, color_to_sdl_color(txt->color));
    SDL_Texture *msg = sdl_get_text_texture(surf_msg);
    sdl_render_image(msg, &txt->base.bounding_box);
    SDL_FreeSurface(surf_msg);
    SDL_DestroyTexture(msg);
  }
}

void asset_render_all() {
    list_t *assets = asset_get_asset_list();
    for (size_t i = 0; i < list_size(assets); i++) {
        asset_render(list_get(assets, i));
    }
}

void asset_render_direct_text(const char *filepath, SDL_Rect bounding_box,
                             const char *text, color_t color){
   TTF_Font *font = asset_cache_obj_get_or_create(ASSET_TEXT, filepath);
    if (!font) {
        printf("Can't load font: %s\n", filepath);
        return;
    }
    SDL_Surface *surf_msg = TTF_RenderText_Solid(font, text, color_to_sdl_color(color));
    if (!surf_msg) {
        printf("Failed to render text: %s\n", TTF_GetError());
        return;
    }
    SDL_Texture *msg = sdl_get_text_texture(surf_msg);
    if (!msg) {
        printf("Failed to create text texture\n");
        SDL_FreeSurface(surf_msg);
        return;
    }
    
    sdl_render_image(msg, &bounding_box);
    SDL_FreeSurface(surf_msg);
    SDL_DestroyTexture(msg);
}

void asset_destroy(asset_t *asset) { 
  if (asset->type == ASSET_TEXT) {
        text_asset_t *text = (text_asset_t *)asset;
        free((char *)text->text);  
    }
   else if (asset->type == ASSET_AUDIO) {
    audio_asset_t *audio = (audio_asset_t *)asset;
    if (audio->music) {
      Mix_HaltMusic(); 
      Mix_FreeMusic(audio->music);
    }
  }
  free(asset); 
}
