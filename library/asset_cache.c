#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <assert.h>

#include "asset_cache.h"
#include "list.h"
#include "sdl_wrapper.h"

static list_t *ASSET_CACHE;

const size_t FONT_SIZE = 18;
const size_t INITIAL_CAPACITY = 5;

typedef struct {
  asset_type_t type;
  const char *filepath;
  void *obj;
} entry_t;

static void asset_cache_free_entry(entry_t *entry) {
  if (entry->type == ASSET_IMAGE) {
    SDL_DestroyTexture(entry->obj);
  }

  else {
    TTF_CloseFont(entry->obj);
  }

  free(entry);
}

void asset_cache_init() {
  ASSET_CACHE =
      list_init(INITIAL_CAPACITY, (free_func_t)asset_cache_free_entry);
}

void asset_cache_destroy() { list_free(ASSET_CACHE); }

entry_t *check_filepath(const char *filepath) {
  size_t len = list_size(ASSET_CACHE);

  for (size_t i = 0; i < len; i++) {
    entry_t *entry = list_get(ASSET_CACHE, i);
    if (strcmp(entry->filepath, filepath) == 0) {
      return entry;
    }
  }
  return NULL;
}
void *asset_cache_obj_get_or_create(asset_type_t ty, const char *filepath) {
  entry_t *entry = check_filepath(filepath);
  entry_t *new_entry = malloc(sizeof(entry_t));
  new_entry->type = ty;
  new_entry->filepath = strdup(filepath);
  void *new_asset = NULL;

  if (!entry) {
    if (ty == ASSET_IMAGE) {
      new_asset = sdl_get_image_texture(filepath);
    } else if (ty == ASSET_TEXT) {
      new_asset = TTF_OpenFont(filepath, FONT_SIZE);
    }
    new_entry->obj = new_asset;
    list_add(ASSET_CACHE, new_entry);
    return new_asset;
  }

  assert(entry->type == ty);
  return entry->obj;
}
