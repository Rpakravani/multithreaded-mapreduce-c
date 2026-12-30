#include "interface.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct mr_out_kv *intermediate_pairs = NULL;
size_t intermediate_count = 0;
size_t intermediate_cap = 0;

struct mr_out_kv *final_pairs = NULL;
size_t final_count = 0;
size_t final_cap = 0;
pthread_mutex_t intermediate_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t final_mutex = PTHREAD_MUTEX_INITIALIZER;

int mr_emit_i(const char *key, const char *value) {
  pthread_mutex_lock(&intermediate_mutex);
  if (intermediate_count >= intermediate_cap) {
    intermediate_cap = intermediate_cap == 0 ? 64 : intermediate_cap * 2;
    intermediate_pairs = realloc(intermediate_pairs, intermediate_cap * sizeof(struct mr_out_kv));
  }

  struct mr_out_kv *kv = &intermediate_pairs[intermediate_count++];

  strncpy(kv->key, key, MAX_KEY_SIZE - 1);
  kv->key[MAX_KEY_SIZE - 1] = '\0';

  kv->value = malloc(sizeof(char[MAX_VALUE_SIZE]));
  strncpy(kv->value[0], value, MAX_VALUE_SIZE - 1);
  kv->value[0][MAX_VALUE_SIZE - 1] = '\0';

  kv->count = 1;
  pthread_mutex_unlock(&intermediate_mutex);
  return 0;
}

int mr_emit_f(const char *key, const char *value) {
  pthread_mutex_lock(&final_mutex);
  if (final_count >= final_cap) {
    final_cap = final_cap == 0 ? 64 : final_cap * 2;
    final_pairs = realloc(final_pairs, final_cap * sizeof(struct mr_out_kv));
  }

  struct mr_out_kv *kv = &final_pairs[final_count++];

  strncpy(kv->key, key, MAX_KEY_SIZE - 1);
  kv->key[MAX_KEY_SIZE - 1] = '\0';

  kv->value = malloc(sizeof(char[MAX_VALUE_SIZE]));
  strncpy(kv->value[0], value, MAX_VALUE_SIZE - 1);
  kv->value[0][MAX_VALUE_SIZE - 1] = '\0';

  kv->count = 1;
  pthread_mutex_unlock(&final_mutex);
  return 0;
}

int compare_kv(const void *a, const void *b) {
  return strcmp(((const struct mr_out_kv *)a)->key, ((const struct mr_out_kv *)b)->key);
}

size_t get_chunk_size(size_t total, size_t threads, size_t index) {
  size_t base = total / threads;
  size_t rem = total % threads;
  return base + (index < rem ? 1 : 0);
}

struct map_arg {
  const struct mr_input *input;
  void (*map)(const struct mr_in_kv *);
  size_t start_idx;
  size_t count;
};

struct reduce_arg {
  struct mr_out_kv *grouped;
  void (*reduce)(const struct mr_out_kv *);
  size_t start_idx;
  size_t count;
};

void *map_worker(void *arg) {
  struct map_arg *m_arg = (struct map_arg *)arg;
  for (size_t i = 0; i < m_arg->count; i++) {
    m_arg->map(&m_arg->input->kv_lst[m_arg->start_idx + i]);
  }
  return NULL;
}

void *reduce_worker(void *arg) {
  struct reduce_arg *r_arg = (struct reduce_arg *)arg;
  for (size_t i = 0; i < r_arg->count; i++) {
    r_arg->reduce(&r_arg->grouped[r_arg->start_idx + i]);
  }
  return NULL;
}

int mr_exec(const struct mr_input *input, void (*map)(const struct mr_in_kv *), size_t mapper_count,
            void (*reduce)(const struct mr_out_kv *), size_t reducer_count,
            struct mr_output *output) {
  intermediate_pairs = NULL;
  intermediate_cap = 0;
  final_pairs = NULL;
  intermediate_count = 0;
  final_count = 0;
  final_cap = 0;

  pthread_t *map_threads = malloc(mapper_count * sizeof(pthread_t));
  struct map_arg *map_args = malloc(mapper_count * sizeof(struct map_arg));

  size_t curr_idx = 0;
  for (size_t i = 0; i < mapper_count; i++) {
    size_t chunk = get_chunk_size(input->count, mapper_count, i);
    map_args[i] = (struct map_arg){input, map, curr_idx, chunk};
    pthread_create(&map_threads[i], NULL, map_worker, &map_args[i]);
    curr_idx += chunk;
  }
  for (size_t i = 0; i < mapper_count; i++)
    pthread_join(map_threads[i], NULL);
  free(map_threads);
  free(map_args);

  qsort(intermediate_pairs, intermediate_count, sizeof(struct mr_out_kv), compare_kv);
  struct mr_out_kv *grouped = malloc(intermediate_count * sizeof(struct mr_out_kv));
  size_t grouped_count = 0;

  size_t i = 0;
  while (i < intermediate_count) {
    size_t j = i;
    while (j < intermediate_count &&
           strcmp(intermediate_pairs[j].key, intermediate_pairs[i].key) == 0) {
      j++;
    }
    struct mr_out_kv *g = &grouped[grouped_count++];
    strncpy(g->key, intermediate_pairs[i].key, MAX_KEY_SIZE - 1);
    g->key[MAX_KEY_SIZE - 1] = '\0';

    g->count = j - i;
    g->value = malloc(g->count * sizeof(char[MAX_VALUE_SIZE]));

    for (size_t k = 0; k < g->count; k++) {
      strncpy(g->value[k], intermediate_pairs[i + k].value[0], MAX_VALUE_SIZE - 1);
      g->value[k][MAX_VALUE_SIZE - 1] = '\0';
    }
    i = j;
  }

  pthread_t *reduce_threads = malloc(reducer_count * sizeof(pthread_t));
  struct reduce_arg *reduce_args = malloc(reducer_count * sizeof(struct reduce_arg));

  curr_idx = 0;
  for (size_t i = 0; i < reducer_count; i++) {
    size_t chunk = get_chunk_size(grouped_count, reducer_count, i);
    reduce_args[i] = (struct reduce_arg){grouped, reduce, curr_idx, chunk};
    pthread_create(&reduce_threads[i], NULL, reduce_worker, &reduce_args[i]);
    curr_idx += chunk;
  }

  for (size_t r = 0; r < reducer_count; r++)
    pthread_join(reduce_threads[r], NULL);
  free(reduce_threads);
  free(reduce_args);

  for (size_t g = 0; g < grouped_count; g++)
    free(grouped[g].value);
  free(grouped);

  if (final_count > 1) {
    qsort(final_pairs, final_count, sizeof(struct mr_out_kv), compare_kv);
  }

  output->kv_lst = final_pairs;
  output->count = final_count;
  final_pairs = NULL;
  final_count = 0;
  final_cap = 0;

  for (size_t i = 0; i < intermediate_count; i++) {
    free(intermediate_pairs[i].value);
  }
  free(intermediate_pairs);

  intermediate_pairs = NULL;
  intermediate_count = 0;
  intermediate_cap = 0;

  return 0;
}
