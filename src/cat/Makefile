FLAGS=-Wall -Wextra -Werror -std=c11

all: s21_cat

rebuild: clean s21_cat

s21_cat:
	gcc $(FLAGS) s21_cat.c -o s21_cat
clean:
	/bin/rm -rf s21_cat
test:
	./test.sh