#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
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
  asset_t *new =
      malloc(ty == ASSET_IMAGE ? sizeof(image_asset_t) : sizeof(text_asset_t));
  assert(new);
  new->type = ty;
  new->bounding_box = bounding_box;
  return new;
}

void asset_make_image_with_body(const char *filepath, body_t *body) {
  // TODO: implement this!
  SDL_Rect *rect = sdl_get_rect(0, 0,
    5, 5);
  asset_t *new_asset = asset_init(ASSET_IMAGE, *rect);
  image_asset_t *new_image_asset = (image_asset_t *)new_asset;
  new_image_asset->texture =
      asset_cache_obj_get_or_create(ASSET_IMAGE, filepath);
  new_image_asset->body = body;
  list_add(ASSET_LIST, &new_image_asset->base);
  
}


void asset_make_image(const char *filepath, SDL_Rect bounding_box) {
  // TODO: copy over your code from project05 and add the asset to the asset
  // list
  asset_t *new_asset = asset_init(ASSET_IMAGE, bounding_box);
  image_asset_t *new_image_asset = (image_asset_t *)new_asset;
  new_image_asset->texture =
      asset_cache_obj_get_or_create(ASSET_IMAGE, filepath);
  new_image_asset->body = NULL;
  list_add(ASSET_LIST, &new_image_asset->base);
}

void asset_make_text(const char *filepath, SDL_Rect bounding_box,
                     const char *text, color_t color) {
  // TODO: copy over your code from project05 and add the asset to the asset
  // list
  asset_t *new_asset = asset_init(ASSET_TEXT, bounding_box);
  text_asset_t *new_text_asset = (text_asset_t *)new_asset;
  new_text_asset->font = asset_cache_obj_get_or_create(ASSET_TEXT, filepath);
  new_text_asset->text = text;
  new_text_asset->color = color;
  list_add(ASSET_LIST, &new_text_asset->base);
}

void asset_reset_asset_list() {
  if (ASSET_LIST != NULL) {
    list_free(ASSET_LIST);
  }
  ASSET_LIST = list_init(INIT_CAPACITY, (free_func_t)asset_destroy);
}

list_t *asset_get_asset_list() { return ASSET_LIST; }

void asset_remove_body(body_t *body) {
  // TODO: implement this!
  for (size_t i=0; i < list_size(ASSET_LIST); i++){
    image_asset_t *asset = (image_asset_t *)list_get(ASSET_LIST, i);

    if (asset->base.type == ASSET_IMAGE && body == asset->body){
        list_remove(ASSET_LIST, i);
        asset_destroy(&asset->base);
    }
  }
}

void asset_render(asset_t *asset) {
  // TODO: copy over your code from project05
  if (asset->type == ASSET_IMAGE) {
    image_asset_t *image = (image_asset_t *)asset;
    if (image->body){
      SDL_Rect bounding_box = sdl_get_body_bounding_box(image->body);
      sdl_render_image(image->texture, &bounding_box);
    }
    else {
      sdl_render_image(image->texture, &image->base.bounding_box);
    }
  
  }

  else if (asset->type == ASSET_TEXT) {
    text_asset_t *text = (text_asset_t *)asset;
    SDL_Color color = {text->color.red, text->color.green, text->color.blue};
    SDL_Surface *surfaceMessage =
        TTF_RenderText_Solid(text->font, text->text, color);
    SDL_Texture *Message = sdl_get_text_texture(surfaceMessage);
    sdl_render_image(Message, &text->base.bounding_box);
    SDL_FreeSurface(surfaceMessage);
    SDL_DestroyTexture(Message);
  }
}

void asset_destroy(asset_t *asset) { free(asset); }