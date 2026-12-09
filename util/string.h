#ifndef __STRING_H__
#define __STRING_H__

#define MAX_STRING_LEN 256

/*
 * See "man 3 strlen"
 */
long strlen(const char *str);

/*
 * See "man 3 strstr"
 */
char *strstr(const char *haystack, const char *needle);

/*
 * See "man 3 strncat"
 */
char *strncat(char *dest, const char *src, long n);

/*
 * Compares the first n characters of two string and returns an integer
 * greater than 0 if the ASCII value of the first mismatch is greater in s1
 * than s2, an interger less than 0 if the ASCII value of the first mismatch
 * is less in s1 than s2, and 0 if they are the same
 *
 * @param s1: a pointer to the first string to compare
 * @param s2: a pointer to the second string to compare to
 * @param n:  a long of the number of characters to look at
 * @returns: an interger greater than 1 if the first mismatch is greater, less
 *           than 1 if the first mismatch is less or 0 if they are the same
 */
int strncmp(const char *s1, const char *s2, long n);

#endif // __STRING_H__
