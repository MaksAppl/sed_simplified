#include <stdio.h>
#include "operations.h"

int main(int argc, char *argv[]) {
	// проверка на количество аргументов
	if (argc != 3) 
	{
		fprintf(stderr, "Usage: %s <file> '<command>'\n", argv[0]);
		return 1;
	}
	return process_sed_command(argv[1], argv[2]);
}
