#include "interface.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Emit ("word", "1") for every word in a line of text. */
static void count_words(const struct mr_in_kv *line) {
  char text[MAX_VALUE_SIZE];
  memcpy(text, line->value, sizeof text);

  char *rest = NULL;
  for (char *word = strtok_r(text, " ", &rest); word != NULL;
       word = strtok_r(NULL, " ", &rest)) {
    mr_emit_i(word, "1");
  }
}

/* Each value is one occurrence, so the total is the number of values. */
static void sum_counts(const struct mr_out_kv *word) {
  char total[MAX_VALUE_SIZE];
  snprintf(total, sizeof total, "%zu", word->count);
  mr_emit_f(word->key, total);
}

int main(void) {
  struct mr_in_kv lines[] = {
      {"1", "red blue red"},
      {"2", "blue green"},
  };
  struct mr_input input = {lines, sizeof lines / sizeof lines[0]};
  struct mr_output output = {NULL, 0};

  if (mr_exec(&input, count_words, 2, sum_counts, 2, &output) != 0) {
    fprintf(stderr, "MapReduce failed\n");
    return 1;
  }

  for (size_t i = 0; i < output.count; i++) {
    printf("%s: %s\n", output.kv_lst[i].key, output.kv_lst[i].value[0]);
    free(output.kv_lst[i].value);
  }
  free(output.kv_lst);
  return 0;
}
