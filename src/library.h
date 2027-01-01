#ifndef LIBRARY_H
#define LIBRARY_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_TITLE      150
#define MAX_AUTHOR      80
#define MAX_ISBN        20
#define MAX_GENRE       50
#define MAX_BOOKS     1000
#define DB_FILE     "library.dat"
#define CSV_FILE    "library.csv"

typedef struct {
    int    id;
    char   title[MAX_TITLE];
    char   author[MAX_AUTHOR];
    char   isbn[MAX_ISBN];
    char   genre[MAX_GENRE];
    int    year;
    int    available;   /* 1 = available, 0 = borrowed */
    int    times_borrowed;
} Book;

typedef enum {
    FIELD_TITLE,
    FIELD_AUTHOR,
    FIELD_GENRE
} SearchField;

typedef enum {
    ORDER_ID,
    ORDER_TITLE,
    ORDER_AUTHOR,
    ORDER_YEAR
} SortOrder;

/* return codes for the borrow/remove functions */
#define OK             1
#define ERR_NOT_FOUND  0
#define ERR_BORROWED  -1
#define ERR_AVAILABLE -2
#define ERR_FULL      -3
#define ERR_DUPLICATE -4

/* file */
int   load_books(const char *path, Book books[], int *total);
int   save_books(const char *path, const Book books[], int total);
int   export_csv(const char *path, const Book books[], int total);
int   import_csv(const char *path, Book books[], int *total, int *skipped);

/* operations (no printf/scanf, so they can be tested) */
int   add_book(Book books[], int *total, const Book *data);
Book *find_by_id(Book books[], int total, int id);
Book *find_by_isbn(Book books[], int total, const char *isbn);
const Book *isbn_taken(const Book books[], int total, const char *isbn, int except_id);
int   isbn_looks_right(const char *isbn);
int   search_books(const Book books[], int total, SearchField field,
                   const char *term, int results[]);
int   remove_book(Book books[], int *total, int id);
int   borrow_book(Book books[], int total, int id);
int   return_book(Book books[], int total, int id);
int   contains_ignore_case(const char *text, const char *term);
int   borrowed_books(const Book books[], int total, int results[]);
int   never_borrowed(const Book books[], int total, int results[]);
int   possible_copies(const Book books[], int total, int first[], int second[]);
int   merge_books(Book books[], int *total, int keep_id, int extra_id);
int   books_between(const Book books[], int total, int from, int to, int results[]);

/* what a book is missing, as bits, for the "missing details" list */
#define MISSING_AUTHOR 1
#define MISSING_ISBN   2
#define MISSING_GENRE  4
#define MISSING_YEAR   8
#define WRONG_ISBN    16   /* there is one, but with a typo in it */
int   missing_fields(const Book *book);
int   missing_details(const Book books[], int total, int results[]);
int   suggest_book(const Book books[], int total, const char *genre, int lucky);
int   count_genres(const Book books[], int total, const char *genres[], int counts[]);
int   count_authors(const Book books[], int total, const char *authors[], int counts[]);
int   genre_demand(const Book books[], int total, const char *genres[], int counts[], int borrows[], int on_shelf[]);
int   rename_genre(Book books[], int total, const char *from, const char *to);
void  sort_books(const Book books[], int total, SortOrder order, const Book *out[]);

/* buffer size for format_column (each UTF-8 character takes up to 4 bytes) */
#define COLUMN_SIZE(width) ((width) * 4 + 1)
void  format_column(char *dest, const char *text, int width);

/* screens */
void  screen_add(Book books[], int *total);
void  screen_edit(Book books[], int total);
void  list_books(const Book books[], int total, SortOrder order);
void  report_available(const Book books[], int total);
void  report_borrowed(const Book books[], int total);
void  report_most_borrowed(const Book books[], int total);
void  report_summary(const Book books[], int total);

/* keyboard input */
void  clear_buffer(void);
int   read_int(const char *prompt, int min, int max);
void  read_string(const char *prompt, char *dest, int size);
void  wait_enter(void);

#endif
