#include "exec.h"
#include "input.h"

#include "util/string.h"

#include <errno.h>    // to dump error message
#include <stdio.h>    // to print output
#include <stdlib.h>   // for malloc, realloc, free
#include <sys/wait.h> // for waitpid

int main() {
	char testStr[] = "Hello";
	// printf("test string length %zu\n", strlen(testStr));
    char testStr2[] = "el";
	// printf("test strstr %c\n",*(strstr(testStr, testStr2)));
	char testStr3[] = "becanany";
	char testStr4[] = "any";
	// printf("test strstr %d\n", (strstr(testStr3, testStr4)));
	// printf("test strstr %c\n", *(strstr(testStr3, testStr4)));
	// printf("%d\n", (testStr3+5));
	// printf("%c\n", *(testStr3+5));
	

	// char *testStr5 = malloc(sizeof(char)*12);
	
	// for (int i = 0; i<10; ++i) {
	// 	testStr5[i] = testStr3[i];
	// }
	// for (int i = 9; i<13; ++i) {
	// 	testStr5[i] = " ";
	// }

	//printf("%s\n", testStr5);
	//printf("%d\n", strlen(testStr5));
	//printf("test");
	//printf("test strcat %s\n", (strncat(testStr3, testStr4, 3)));
	// printf("test strcat len %d\n", strlen(strncat(testStr3, testStr4, 3)));

	printf("test teststr same: %d\n", strncmp(testStr3, testStr3, 8));
	printf("test teststr greater: %d\n", strncmp(testStr3, testStr4, 8));
	printf("test teststr less: %d\n", strncmp(testStr4, testStr3, 8));

	return 0;
}
