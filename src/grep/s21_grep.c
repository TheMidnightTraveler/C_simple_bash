#include <errno.h>
#include <getopt.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PATTERNS 100
#define MAX_LINE_LENGTH 1024
#define MAX_OPTION_LENGTH 64

typedef struct Flags {
  int e, i, v, c, l, n, h, s, f, o;
  int wrong_flag;
} Flags;

typedef struct PatternsData {
  regex_t patterns[MAX_PATTERNS];
  int patterns_count;
} PatternsData;

typedef struct NewArgvData {
  char** new_argv;
  int size;
} NewArgvData;

typedef struct PrintContext {
  const Flags* flags;
  char* line;
  int file_amount;
  const char* filename;
  char* last_printed_ch;
  int line_num;
} PrintContext;

char* my_strdup(const char* s);
void free_regex_patterns(PatternsData* patterns_data);
int add_pattern(const Flags* flags, PatternsData* patterns_data,
                const char* pattern);
int add_patterns_from_file(const Flags* flags, PatternsData* patterns_data,
                           const char* filename);
Flags get_flags(const int argc, char* const* argv, PatternsData* patterns_data);
void handle_o_flag(PrintContext* ctx, const PatternsData* patterns_data);
int print_match(PrintContext* ctx);
int search_pattern(const PatternsData* patterns_data, const Flags* flags,
                   const int file_amount, const char* filename);
NewArgvData* get_new_argv_order(const int* argc, char*** argv,
                                int* first_file_ind);

int main(int argc, char** argv) {
  int result = 0;

  PatternsData patterns_data;
  patterns_data.patterns_count = 0;

  int first_file_ind = 0;
  NewArgvData* new_argv_data =
      get_new_argv_order(&argc, &argv, &first_file_ind);

  if (!new_argv_data) result = 1;

  Flags flags = {0};
  if (result == 0)
    flags =
        get_flags(new_argv_data->size, new_argv_data->new_argv, &patterns_data);
  if (result == 0 && (flags.wrong_flag || argc < 3) && !flags.s) {
    fprintf(stderr, "Usage: %s <pattern> <file>\n", argv[0]);
    result = 1;
  }

  if (patterns_data.patterns_count == 0 && result == 0) {
    if (add_pattern(&flags, &patterns_data,
                    new_argv_data->new_argv[first_file_ind])) {
      ++first_file_ind;
    } else if (!flags.s) {
      fprintf(stderr, "Error compiling pattern");
      result = 1;
    }
  }

  int filenames_size = new_argv_data->size - first_file_ind;
  if (result == 0) {
    for (int i = first_file_ind, file_num = 1; i < new_argv_data->size;
         ++i, ++file_num) {
      if (!search_pattern(&patterns_data, &flags, filenames_size,
                          new_argv_data->new_argv[i]) &&
          !flags.v) {
        fprintf(stderr, "Error searching pattern");
        result = 1;
      }
    }
  }

  free_regex_patterns(&patterns_data);

  for (int i = 1; i < new_argv_data->size && new_argv_data->new_argv[i] != NULL;
       ++i) {
    free(new_argv_data->new_argv[i]);
  }
  free(new_argv_data->new_argv);
  free(new_argv_data);

  return result;
}

char* my_strdup(const char* s) {
  size_t len = strlen(s) + 1;
  char* new_str = malloc(len);
  if (new_str) {
    memcpy(new_str, s, len);
  }
  return new_str;
}

void free_regex_patterns(PatternsData* patterns_data) {
  for (int i = 0; i < patterns_data->patterns_count; ++i) {
    regfree(&patterns_data->patterns[i]);
  }
}

int add_pattern(const Flags* flags, PatternsData* patterns_data,
                const char* pattern) {
  int* patterns_count = &patterns_data->patterns_count;

  int reg_flags = strchr(pattern, '?') == NULL ? REG_EXTENDED : 0;
  if (flags->i) {
    reg_flags |= REG_ICASE;
  }

  int result =
      regcomp(&patterns_data->patterns[*patterns_count], pattern, reg_flags);

  *patterns_count += !result;
  return !result;
}

int add_patterns_from_file(const Flags* flags, PatternsData* patterns_data,
                           const char* filename) {
  FILE* file = fopen(filename, "r");
  if (file == NULL) {
    if (!flags->s) {
      fprintf(stderr, "grep: %s: %s\n", filename, strerror(errno));
    }
    return 0;
  }

  int result = 1;

  char line[MAX_LINE_LENGTH];
  while (fgets(line, sizeof(line), file) != NULL) {
    size_t len = strlen(line);
    if (len > 0 && line[len - 1] == '\n') {
      line[len - 1] = '\0';
    }

    if (strlen(line) > 0) {
      if (!add_pattern(flags, patterns_data, line)) {
        fclose(file);
        result = 0;
        break;
      }
    }
  }

  fclose(file);
  return result;
}

Flags get_flags(const int argc, char* const* argv,
                PatternsData* patterns_data) {
  Flags flags = {0};
  int opt;
  while ((opt = getopt(argc, argv, "e:ivclnhsf:o")) != -1) {
    if (opt == 'e') {
      ++flags.e;
      if (!add_pattern(&flags, patterns_data, optarg)) {
        flags.wrong_flag = 1;
      }
    } else if (opt == 'i')
      ++flags.i;
    else if (opt == 'v')
      ++flags.v;
    else if (opt == 'c')
      ++flags.c;
    else if (opt == 'l')
      ++flags.l;
    else if (opt == 'n')
      ++flags.n;
    else if (opt == 'h')
      ++flags.h;
    else if (opt == 's')
      ++flags.s;
    else if (opt == 'f') {
      ++flags.f;
      if (!add_patterns_from_file(&flags, patterns_data, optarg)) {
        flags.wrong_flag = 1;
      }
    } else if (opt == 'o')
      ++flags.o;
    else {
      flags.wrong_flag = 1;
    }
  }

  return flags;
}

void handle_o_flag(PrintContext* ctx, const PatternsData* patterns_data) {
  for (int i = 0; i < patterns_data->patterns_count; ++i) {
    regmatch_t matches[1];
    char* pos = ctx->line;

    while (regexec(&patterns_data->patterns[i], pos, 1, matches, 0) == 0) {
      if (!ctx->flags->c && !ctx->flags->l) {
        if (!ctx->flags->h && ctx->file_amount > 1) {
          printf("%s:", ctx->filename);
          *ctx->last_printed_ch = ':';
        }
        if (ctx->flags->n) {
          printf("%d:", ctx->line_num);
          *ctx->last_printed_ch = ':';
        }
        printf("%.*s\n", (int)(matches[0].rm_eo - matches[0].rm_so),
               pos + matches[0].rm_so);
        *ctx->last_printed_ch = '\n';
      }

      pos += matches[0].rm_eo;
    }
  }
}

int print_match(PrintContext* ctx) {
  int result = 1;
  if (!ctx->flags->c && !ctx->flags->l && !ctx->flags->h &&
      ctx->file_amount > 1) {
    if (!(ctx->flags->o && ctx->flags->v)) {
      printf("%s:", ctx->filename);
      *ctx->last_printed_ch = ':';
    }
  }
  if (ctx->flags->l) {
    printf("%s\n", ctx->filename);
    *ctx->last_printed_ch = '\n';
    result = 0;
  } else if (ctx->flags->n && !ctx->flags->c) {
    if (!(ctx->flags->o && ctx->flags->v)) {
      printf("%d:%s", ctx->line_num, ctx->line);
      *ctx->last_printed_ch = ctx->line[strlen(ctx->line) - 1];
    }
  } else if (!ctx->flags->c) {
    if (!(ctx->flags->o && ctx->flags->v)) {
      printf("%s", ctx->line);
      *ctx->last_printed_ch = ctx->line[strlen(ctx->line) - 1];
    }
  }

  return result;
}

int search_pattern(const PatternsData* patterns_data, const Flags* flags,
                   const int file_amount, const char* filename) {
  int patterns_count = patterns_data->patterns_count, result = 1;
  FILE* file = fopen(filename, "r");
  if (file == NULL || patterns_count == 0) {
    result = 0;
    return result;
  }

  char line[MAX_LINE_LENGTH];
  int line_num = 0;
  int matches_num = 0;

  char last_printed_ch = ' ';
  while (fgets(line, sizeof(line), file) != NULL) {
    ++line_num;

    int should_print = 0;
    for (int i = 0; i < patterns_count; ++i) {
      if (regexec(&patterns_data->patterns[i], line, 0, NULL, 0) == 0) {
        should_print = 1;
        break;
      }
    }

    if (flags->v) should_print = !should_print;

    if (should_print) {
      ++matches_num;

      PrintContext ctx = {
          flags, line, file_amount, filename, &last_printed_ch, line_num};
      if (flags->o && !flags->v && !flags->l) {
        handle_o_flag(&ctx, patterns_data);
      } else {
        if (!print_match(&ctx)) break;
      }
    }
  }
  if (flags->c && !flags->l && !flags->h && file_amount > 1)
    printf("%s:", filename);
  if (flags->c && !flags->l) {
    last_printed_ch = '\n';
    printf("%d\n", matches_num);
  }
  if (!flags->l && last_printed_ch != '\n' && matches_num > 0 &&
      !(flags->v && flags->o))
    putchar('\n');

  fclose(file);
  return result;
}

NewArgvData* get_new_argv_order(const int* argc, char*** argv,
                                int* first_file_ind) {
  char flags[*argc][MAX_OPTION_LENGTH];
  char e_options[*argc][MAX_OPTION_LENGTH];
  char f_options[*argc][MAX_OPTION_LENGTH];
  char* filenames[*argc];

  int flags_size, e_options_size, f_options_size, filenames_size;
  flags_size = e_options_size = f_options_size = filenames_size = 0;

  for (int i = 1; i < *argc; ++i) {
    int option_len = strlen((*argv)[i]);
    if ((*argv)[i][0] == '-' && option_len < MAX_OPTION_LENGTH) {
      char last_flag_ch = (*argv)[i][strlen((*argv)[i]) - 1];
      if ((last_flag_ch == 'e' || last_flag_ch == 'f') && i + 1 < *argc) {
        int ef_option_len = option_len + strlen((*argv)[i + 1]) + 1;
        char new_opt[ef_option_len];
        sprintf(new_opt, "%s%s", (*argv)[i], (*argv)[i + 1]);
        strcpy(last_flag_ch == 'e' ? e_options[e_options_size++]
                                   : f_options[f_options_size++],
               new_opt);
        ++i;
      } else {
        strcpy(flags[flags_size], (*argv)[i]);
        ++flags_size;
      }
    } else
      filenames[filenames_size++] = (*argv)[i];
  }

  int new_argv_capacity =
      flags_size + f_options_size + e_options_size + filenames_size + 2;
  char** new_argv = malloc(new_argv_capacity * sizeof(char*));
  NewArgvData* output = malloc(sizeof(NewArgvData));

  if (!new_argv) new_argv = NULL;
  if (!output) output = NULL;

  if (new_argv && output) {
    new_argv[0] = (*argv)[0];
    for (int i = 0, j = 1; i < flags_size; ++i, ++j)
      new_argv[j] = my_strdup(flags[i]);
    for (int i = 0, j = flags_size + 1; i < f_options_size; ++i, ++j)
      new_argv[j] = my_strdup(f_options[i]);
    for (int i = 0, j = flags_size + f_options_size + 1; i < e_options_size;
         ++i, ++j)
      new_argv[j] = my_strdup(e_options[i]);
    for (int i = 0, j = flags_size + f_options_size + e_options_size + 1;
         i < filenames_size; ++i, ++j)
      new_argv[j] = my_strdup(filenames[i]);

    new_argv[flags_size + f_options_size + e_options_size + filenames_size +
             1] = NULL;
    *first_file_ind = flags_size + f_options_size + e_options_size + 1;
    output->new_argv = new_argv;
    output->size = new_argv_capacity - 1;
  }
  return output;
}
