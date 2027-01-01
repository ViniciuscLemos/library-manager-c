#include "library.h"
#include <time.h>

/* static so it doesn't go on the stack (it's about 300 KB) */
static Book collection[MAX_BOOKS];
static int book_count = 0;

static void add_sample(int *total, const char *title, const char *author,
                       const char *isbn, const char *genre, int year) {
    Book b = {0};
    snprintf(b.title, MAX_TITLE, "%s", title);
    snprintf(b.author, MAX_AUTHOR, "%s", author);
    snprintf(b.isbn, MAX_ISBN, "%s", isbn);
    snprintf(b.genre, MAX_GENRE, "%s", genre);
    b.year = year;
    add_book(collection, total, &b);
}

static void add_samples(int *total) {
    printf("Adding sample books...\n");
    add_sample(total, "The Pragmatic Programmer", "David Thomas & Andrew Hunt",
               "978-0135957059", "Technology", 2019);
    add_sample(total, "Clean Code", "Robert C. Martin", "978-0132350884", "Technology", 2008);
    add_sample(total, "Dom Casmurro", "Machado de Assis", "978-8535917239", "Literature", 1899);

    /* some made-up borrows so the report isn't empty */
    collection[0].times_borrowed = 5;
    collection[1].times_borrowed = 8;
    collection[2].times_borrowed = 12;
    collection[2].available = 0;

    save_books(DB_FILE, collection, *total);
    printf("%d sample books added!\n", *total);
}

static void show_result(int code, const char *success) {
    switch (code) {
        case OK:            printf("%s\n", success); break;
        case ERR_NOT_FOUND: printf("Book not found.\n"); break;
        case ERR_BORROWED:  printf("The book is borrowed.\n"); break;
        case ERR_AVAILABLE: printf("This book isn't borrowed.\n"); break;
        default:            printf("Operation not done.\n");
    }
}

static void screen_search(SearchField field) {
    char term[MAX_TITLE];
    int results[MAX_BOOKS];

    const char *prompt = field == FIELD_AUTHOR ? "Type the author (or part of it)"
                       : field == FIELD_GENRE  ? "Type the genre (or part of it)"
                       : "Type the title (or part of it)";
    read_string(prompt, term, MAX_TITLE);
    int count = search_books(collection, book_count, field, term, results);
    if (count == 0) {
        printf("No books found.\n");
        return;
    }
    printf("\n%d result(s):\n", count);
    for (int i = 0; i < count; i++) {
        const Book *b = &collection[results[i]];
        printf("  [%d] %s - %s (%s)\n",
               b->id, b->title, b->author,
               b->available ? "Available" : "Borrowed");
    }
}

static void screen_years(void) {
    int results[MAX_BOOKS];
    int from = read_int("From the year", 1000, 2100);
    int to = read_int("To the year", 1000, 2100);
    int count = books_between(collection, book_count, from, to, results);
    if (count == 0) {
        printf("No books from that period.\n");
        return;
    }
    printf("\n%d book(s):\n", count);
    for (int i = 0; i < count; i++) {
        const Book *b = &collection[results[i]];
        printf("  %d  [%d] %s - %s (%s)\n", b->year, b->id, b->title, b->author,
               b->available ? "Available" : "Borrowed");
    }
}

/* a book on the shelf now, picked at random among the least borrowed */
static void screen_suggest(void) {
    char genre[MAX_GENRE];
    read_string("Genre (Enter for any)", genre, (int)sizeof genre);
    int i = suggest_book(collection, book_count, genre, rand());
    if (i < 0) {
        printf("No available book%s%s.\n", genre[0] ? " in " : "", genre);
        return;
    }
    const Book *b = &collection[i];
    printf("\n  How about [%d] %s - %s (%d)?\n", b->id, b->title, b->author, b->year);
    printf("  %s, borrowed %d time(s). Option 6 borrows it.\n", b->genre[0] ? b->genre : "No genre", b->times_borrowed);
}

/* the same book typed twice, usually one with ISBN and one without after an import */
static void screen_copies(void) {
    int first[MAX_BOOKS], second[MAX_BOOKS];
    int count = possible_copies(collection, book_count, first, second);
    printf("\n--- SAME BOOK TWICE? ---\n");
    for (int k = 0; k < count; k++) {
        const Book *a = &collection[first[k]];
        const Book *b = &collection[second[k]];
        printf("  %d) [%d] %s (ISBN %s) and [%d] %s (ISBN %s) - %s\n",
               k + 1, a->id, a->title, a->isbn[0] ? a->isbn : "none",
               b->id, b->title, b->isbn[0] ? b->isbn : "none", a->author);
    }
    if (count == 0) {
        printf("  No book shows up twice.\n");
        return;
    }
    printf("\n  A real second copy can stay. If it was typed twice, merging keeps one book with\n"
           "  the details and the borrows of both.\n");
    int pick = read_int("Merge which line? (0 for none)", 0, count);
    if (pick == 0) return;

    int keep = collection[first[pick - 1]].id, extra = collection[second[pick - 1]].id;
    int r = merge_books(collection, &book_count, keep, extra);
    if (r == ERR_BORROWED) {
        printf("Both are borrowed right now, so there are two copies. Nothing merged.\n");
        return;
    }
    if (r == OK) save_books(DB_FILE, collection, book_count);
    show_result(r, "Merged!");
    const Book *b = find_by_id(collection, book_count, keep);
    if (r == OK && b != NULL) {
        printf("  [%d] %s - %s (%d), ISBN %s, borrowed %d time(s)\n", b->id, b->title, b->author,
               b->year, b->isbn[0] ? b->isbn : "none", b->times_borrowed);
    }
}

/* fixes how a genre is written in every book at once, or merges two of them */
static void screen_rename_genre(void) {
    const char *genres[MAX_BOOKS];
    int counts[MAX_BOOKS];
    int found = count_genres(collection, book_count, genres, counts);
    printf("\n--- RENAME A GENRE ---\n");
    if (found == 0) {
        printf("  No book has a genre yet.\n");
        return;
    }
    for (int i = 0; i < found; i++) printf("  %-22s %d\n", genres[i], counts[i]);

    char from[MAX_GENRE], to[MAX_GENRE];
    read_string("Genre to rename", from, MAX_GENRE);
    read_string("New name (an existing genre merges both)", to, MAX_GENRE);
    int changed = rename_genre(collection, book_count, from, to);
    if (changed == 0) {
        printf("Nothing changed%s.\n", to[0] == '\0' ? " (the new name was empty)" : ": no book has that genre");
        return;
    }
    save_books(DB_FILE, collection, book_count);
    printf("%d book(s) now in \"%s\".\n", changed, to);
}

/* which genres get borrowed the most for the books they have, to know what to buy next */
static void screen_demand(void) {
    const char *genres[MAX_BOOKS];
    int counts[MAX_BOOKS], borrows[MAX_BOOKS], on_shelf[MAX_BOOKS];
    int found = genre_demand(collection, book_count, genres, counts, borrows, on_shelf);
    printf("\n--- GENRES BY DEMAND ---\n");
    if (found == 0) {
        printf("  No book has a genre yet.\n");
        return;
    }
    char name[COLUMN_SIZE(22)];
    format_column(name, "Genre", 22);
    printf("  %s %6s %8s %9s\n", name, "Books", "Borrows", "Per book");
    for (int i = 0; i < found; i++) {
        format_column(name, genres[i], 22);
        printf("  %s %6d %8d %9.1f%s\n", name, counts[i], borrows[i], (double)borrows[i] / counts[i],
               on_shelf[i] == 0 ? "  all borrowed now" : "");
    }
}

/* what's left empty in each book, usually after an import with only the titles */
static void screen_missing(void) {
    int results[MAX_BOOKS];
    int count = missing_details(collection, book_count, results);
    printf("\n--- BOOKS MISSING DETAILS ---\n");
    for (int k = 0; k < count; k++) {
        const Book *b = &collection[results[k]];
        int missing = missing_fields(b);
        char what[64] = "";
        if (missing & MISSING_AUTHOR) strcat(what, ", author");
        if (missing & MISSING_ISBN)   strcat(what, ", ISBN");
        if (missing & MISSING_GENRE)  strcat(what, ", genre");
        if (missing & MISSING_YEAR)   strcat(what, ", year");
        printf("  [%d] %s - ", b->id, b->title);
        if (what[0]) printf("no %s", what + 2);
        if (missing & WRONG_ISBN) printf("%sISBN %s has a wrong digit", what[0] ? ", " : "", b->isbn);
        printf("\n");
    }
    if (count == 0) {
        printf("  Every book has author, a valid ISBN, genre and year.\n");
    } else {
        printf("\n  %d of %d book(s). Option 5 fixes them.\n", count, book_count);
    }
}

/* the ISBN on the back cover, typed with or without the dashes */
static void screen_isbn(void) {
    char isbn[MAX_ISBN * 2];
    read_string("Type the ISBN", isbn, (int)sizeof isbn);
    const Book *b = find_by_isbn(collection, book_count, isbn);
    if (b == NULL) {
        printf("No book with this ISBN.\n");
        return;
    }
    printf("\n  [%d] %s - %s (%d)\n", b->id, b->title, b->author, b->year);
    printf("  Genre: %s | ISBN: %s | %s, borrowed %d time(s)\n",
           b->genre, b->isbn, b->available ? "Available" : "Borrowed", b->times_borrowed);
}

/* a list typed in a spreadsheet, or a library.csv from another computer */
static void screen_import(void) {
    char path[256];
    read_string("CSV file (Enter for " CSV_FILE ")", path, (int)sizeof path);
    if (path[0] == '\0') snprintf(path, sizeof path, "%s", CSV_FILE);
    int skipped;
    int added = import_csv(path, collection, &book_count, &skipped);
    if (added < 0) {
        printf("Couldn't read %s, or it has no \"title\" column in the first line.\n", path);
        return;
    }
    if (added > 0) save_books(DB_FILE, collection, book_count);
    printf("\n%d book(s) added.", added);
    if (skipped > 0) printf(" %d line(s) skipped: no title, an ISBN already here, or the collection is full.", skipped);
    printf("\n");
}

int main(void) {
    int *total = &book_count;
    int option = -1;

    printf("=================================\n");
    printf("  LIBRARY MANAGEMENT\n");
    printf("  SYSTEM\n");
    printf("=================================\n");

    srand((unsigned)time(NULL));
    int loaded = load_books(DB_FILE, collection, total);
    if (loaded == 1) {
        printf("Data loaded: %d book(s) in the collection.\n", *total);
    } else if (loaded == -1) {
        printf("Warning: %s is corrupted. Renaming it to %s.bak and starting from scratch.\n",
               DB_FILE, DB_FILE);
        remove(DB_FILE ".bak");
        rename(DB_FILE, DB_FILE ".bak");
        add_samples(total);
    } else {
        printf("No saved data. Starting an empty collection.\n");
        add_samples(total);
    }

    while (option != 0) {
        printf("\n=================================\n");
        printf("  MAIN MENU\n");
        printf("=================================\n");
        printf(" 1. Add book\n");
        printf(" 2. List all books\n");
        printf(" 3. Search by title\n");
        printf(" 4. Search by author\n");
        printf(" 5. Edit book\n");
        printf(" 6. Borrow book\n");
        printf(" 7. Return book\n");
        printf(" 8. Remove book\n");
        printf(" 9. Available books\n");
        printf("10. Most borrowed\n");
        printf("11. Collection summary\n");
        printf("12. Search by genre\n");
        printf("13. Export to CSV\n");
        printf("14. Borrowed books\n");
        printf("15. Find by ISBN\n");
        printf("16. Books from a period\n");
        printf("17. Import from CSV\n");
        printf("18. Something to read\n");
        printf("19. Same book twice?\n");
        printf("20. Books missing details\n");
        printf("21. Rename a genre\n");
        printf("22. Genres by demand\n");
        printf(" 0. Quit\n\n");

        option = read_int("Choose", 0, 22);

        switch (option) {
            case 1:
                screen_add(collection, total);
                break;

            case 2: {
                int order = read_int("Order: 1) ID  2) Title  3) Author  4) Year", 1, 4);
                list_books(collection, *total, (SortOrder)(order - 1));
                break;
            }

            case 3:
                screen_search(FIELD_TITLE);
                break;

            case 4:
                screen_search(FIELD_AUTHOR);
                break;

            case 5:
                screen_edit(collection, *total);
                break;

            case 6: {
                int id = read_int("ID of the book to borrow", 1, 99999);
                int r = borrow_book(collection, *total, id);
                if (r == OK) save_books(DB_FILE, collection, *total);
                show_result(r, "Book borrowed!");
                break;
            }

            case 7: {
                int id = read_int("ID of the book to return", 1, 99999);
                int r = return_book(collection, *total, id);
                if (r == OK) save_books(DB_FILE, collection, *total);
                show_result(r, "Book returned!");
                break;
            }

            case 8: {
                int id = read_int("ID of the book to remove", 1, 99999);
                Book *b = find_by_id(collection, *total, id);
                if (b == NULL || !b->available) {
                    /* not found or borrowed: say why before asking anything */
                    show_result(b == NULL ? ERR_NOT_FOUND : ERR_BORROWED, "");
                    break;
                }
                printf("Remove \"%s\" by %s? ", b->title, b->author);
                if (read_int("1) Yes  2) No", 1, 2) != 1) {
                    printf("Nothing removed.\n");
                    break;
                }
                int r = remove_book(collection, total, id);
                if (r == OK) save_books(DB_FILE, collection, *total);
                show_result(r, "Book removed.");
                break;
            }

            case 9:
                report_available(collection, *total);
                break;

            case 10:
                report_most_borrowed(collection, *total);
                break;

            case 11:
                report_summary(collection, *total);
                break;

            case 12:
                screen_search(FIELD_GENRE);
                break;

            case 13:
                if (export_csv(CSV_FILE, collection, *total)) {
                    printf("\n%d book(s) saved to %s (opens in Excel or Google Sheets).\n", *total, CSV_FILE);
                } else {
                    printf("\nCouldn't write %s.\n", CSV_FILE);
                }
                break;

            case 14:
                report_borrowed(collection, *total);
                break;

            case 15:
                screen_isbn();
                break;

            case 16:
                screen_years();
                break;

            case 17:
                screen_import();
                break;

            case 18:
                screen_suggest();
                break;

            case 19:
                screen_copies();
                break;

            case 20:
                screen_missing();
                break;

            case 21:
                screen_rename_genre();
                break;

            case 22:
                screen_demand();
                break;

            case 0:
                printf("\nQuitting... Data saved. Bye!\n");
                break;
        }

        if (option != 0) wait_enter();
    }

    return 0;
}
