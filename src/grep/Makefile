FLAGS=-Wall -Wextra -Werror -std=c11

all: s21_grep

rebuild: clean s21_grep

s21_grep:
	gcc $(FLAGS) s21_grep.c -o s21_grep
clean:
	/bin/rm -rf s21_grep
test:
	./test.sh