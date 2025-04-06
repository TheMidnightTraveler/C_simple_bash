#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct PrintContext {
  int line_num;
  int is_first_line;
  int prev_file_last_ch;
} PrintContext;

typedef struct Flags {
  int b, n, s, E, T, v;
} Flags;

Flags get_flags(const int argc, char* const* argv);
int is_newlines_continuation(FILE* file, const int* curr_ch,
                             const PrintContext* context);
int should_print_line_num(const Flags* flags, const int* curr_ch,
                          const int* prev_ch);
void print_v_flag_char(int ch);
void skip_newlines(int* ch, FILE* file);
void print_file(const Flags* flags, const char* filename,
                PrintContext* context);

int main(int argc, char** argv) {
  Flags flags = get_flags(argc, argv);
  PrintContext context = {0, 1, '\n'};

  for (int i = 1; i < argc; ++i) print_file(&flags, argv[i], &context);

  return 0;
}

Flags get_flags(const int argc, char* const* argv) {
  Flags flags = {0};
  struct option long_flags[] = {{"number-nonblank", no_argument, NULL, 'b'},
                                {"number", no_argument, NULL, 'n'},
                                {"squeeze-blank", no_argument, NULL, 's'}};
  int opt;
  while ((opt = getopt_long(argc, argv, "bnsetETv", long_flags, 0)) != -1) {
    if (opt == 'b')
      flags.b = 1;
    else if (opt == 'e')
      flags.E = flags.v = 1;
    else if (opt == 'n')
      flags.n = 1;
    else if (opt == 's')
      flags.s = 1;
    else if (opt == 't')
      flags.T = flags.v = 1;
    else if (opt == 'E')
      flags.E = 1;
    else if (opt == 'T')
      flags.T = 1;
    else if (opt == 'v')
      flags.v = 1;
  }

  return flags;
}

int is_newlines_continuation(FILE* file, const int* curr_ch,
                             const PrintContext* context) {
  int is_curr_and_prev_ch_newlines =
      context->prev_file_last_ch == '\n' && *curr_ch == '\n';
  return !context->is_first_line && ftell(file) == 1 &&
         is_curr_and_prev_ch_newlines;
}

int should_print_line_num(const Flags* flags, const int* curr_ch,
                          const int* prev_ch) {
  return *prev_ch == '\n' &&
         ((flags->n && !flags->b) || (flags->b && *curr_ch != '\n'));
}

void print_v_flag_char(int ch) {
  if (ch >= 128) {
    printf("M-");
    ch -= 128;
  }

  if (ch < 32)
    printf("^%c", ch + '@');
  else if (ch == 127)
    printf("^?");
  else
    putchar(ch);
}

void skip_newlines(int* ch, FILE* file) { while ((*ch = fgetc(file)) == '\n'); }

void print_file(const Flags* flags, const char* filename,
                PrintContext* context) {
  FILE* file = fopen(filename, "r");
  if (file == NULL) return;

  int curr_ch = fgetc(file);
  int prev_ch = context->prev_file_last_ch;

  if (flags->s && is_newlines_continuation(file, &curr_ch, context)) {
    skip_newlines(&curr_ch, file);
  }

  while (curr_ch != EOF) {
    if (should_print_line_num(flags, &curr_ch, &prev_ch)) {
      printf("%6d\t", ++context->line_num);
    }

    if (flags->E && curr_ch == '\n') putchar('$');

    if (flags->s && curr_ch == '\n' && prev_ch == '\n') {
      putchar('\n');
      context->is_first_line = 0;
      skip_newlines(&curr_ch, file);
      continue;
    }

    if (flags->v && curr_ch != '\n' && curr_ch != '\t')
      print_v_flag_char(curr_ch);
    else if (flags->T && curr_ch == '\t')
      printf("^I");
    else
      putchar(curr_ch);

    prev_ch = curr_ch;
    curr_ch = fgetc(file);
  }

  context->prev_file_last_ch = prev_ch;
  fclose(file);
}
