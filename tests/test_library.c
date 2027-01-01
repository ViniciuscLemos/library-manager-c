/* make test. No framework: CHECK counts what passed and shows what failed */

#include "../src/library.h"

static int passed = 0, failed = 0;

#define CHECK(cond) do {                                              \
    if (cond) { passed++; }                                           \
    else { failed++; printf("  FAILED  %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static Book collection[MAX_BOOKS];
static Book loaded[MAX_BOOKS];

static Book new_book(const char *title, const char *author, int year) {
    Book b = {0};
    snprintf(b.title, MAX_TITLE, "%s", title);
    snprintf(b.author, MAX_AUTHOR, "%s", author);
    b.year = year;
    return b;
}

static int fill(void) {
    int total = 0;
    Book a = new_book("Clean Code", "Robert C. Martin", 2008);
    Book b = new_book("Dom Casmurro", "Machado de Assis", 1899);
    Book c = new_book("Memórias Póstumas de Brás Cubas", "Machado de Assis", 1881);
    add_book(collection, &total, &a);
    add_book(collection, &total, &b);
    add_book(collection, &total, &c);
    return total;
}

static void test_add_generates_ids(void) {
    int total = fill();
    CHECK(total == 3);
    CHECK(collection[0].id == 1 && collection[2].id == 3);
    CHECK(collection[1].available == 1);
    CHECK(collection[1].times_borrowed == 0);

    /* after removing the last one, the id goes back to max+1 */
    CHECK(remove_book(collection, &total, 3) == OK);
    Book d = new_book("New", "Author", 2020);
    CHECK(add_book(collection, &total, &d) == 3);
}

static void test_same_isbn_is_refused(void) {
    int total = 0;
    Book a = new_book("Dom Casmurro", "Machado de Assis", 1899);
    Book b = new_book("Dom Casmurro (again)", "Machado de Assis", 1899);
    Book c = new_book("No ISBN", "Someone", 2000);
    Book d = new_book("Also no ISBN", "Someone", 2001);
    snprintf(a.isbn, MAX_ISBN, "978-85-359-0277-1");
    snprintf(b.isbn, MAX_ISBN, "9788535902771");

    CHECK(add_book(collection, &total, &a) == 1);
    CHECK(add_book(collection, &total, &b) == ERR_DUPLICATE);
    CHECK(total == 1);
    CHECK(add_book(collection, &total, &c) == 2);
    CHECK(add_book(collection, &total, &d) == 3);
    CHECK(find_by_isbn(collection, total, " 978 8535902771 ") == &collection[0]);
    CHECK(find_by_isbn(collection, total, "") == NULL);
}

static void test_search_is_case_insensitive(void) {
    int total = fill();
    int r[MAX_BOOKS];

    CHECK(search_books(collection, total, FIELD_TITLE, "clean", r) == 1 && r[0] == 0);
    CHECK(search_books(collection, total, FIELD_TITLE, "CASMURRO", r) == 1 && r[0] == 1);
    CHECK(search_books(collection, total, FIELD_AUTHOR, "machado", r) == 2);
    CHECK(search_books(collection, total, FIELD_TITLE, "nonexistent", r) == 0);

    snprintf(collection[1].genre, MAX_GENRE, "Literature");
    snprintf(collection[2].genre, MAX_GENRE, "Brazilian literature");
    CHECK(search_books(collection, total, FIELD_GENRE, "LITERATURE", r) == 2 && r[0] == 1);
    CHECK(search_books(collection, total, FIELD_TITLE, "", r) == 3);
    /* words in any order, each one somewhere in the title */
    CHECK(search_books(collection, total, FIELD_TITLE, "casmurro dom", r) == 1 && r[0] == 1);
    CHECK(search_books(collection, total, FIELD_TITLE, "  memorias   bras ", r) == 1 && r[0] == 2);
    CHECK(search_books(collection, total, FIELD_TITLE, "dom code", r) == 0);
    CHECK(search_books(collection, total, FIELD_AUTHOR, "assis machado", r) == 2);

    CHECK(contains_ignore_case("Clean Code", "N CO"));
    CHECK(!contains_ignore_case("abc", "abcd"));
    /* accents don't matter either way: nobody types them in a search */
    CHECK(contains_ignore_case("Memórias Póstumas de Brás Cubas", "memorias postumas"));
    CHECK(contains_ignore_case("Machado de Assis", "MÁCHADO"));
    CHECK(contains_ignore_case("Ficção científica", "ficcao"));
    CHECK(!contains_ignore_case("Dom Casmurro", "casmurra"));
}

static void test_borrow_and_return(void) {
    int total = fill();

    CHECK(borrow_book(collection, total, 1) == OK);
    CHECK(collection[0].available == 0 && collection[0].times_borrowed == 1);
    CHECK(borrow_book(collection, total, 1) == ERR_BORROWED);
    CHECK(borrow_book(collection, total, 99) == ERR_NOT_FOUND);

    CHECK(return_book(collection, total, 1) == OK);
    CHECK(return_book(collection, total, 1) == ERR_AVAILABLE);
    CHECK(borrow_book(collection, total, 1) == OK);
    CHECK(collection[0].times_borrowed == 2);
}

static void test_remove_keeps_order(void) {
    int total = fill();

    CHECK(borrow_book(collection, total, 2) == OK);
    CHECK(remove_book(collection, &total, 2) == ERR_BORROWED);
    CHECK(total == 3);

    CHECK(return_book(collection, total, 2) == OK);
    CHECK(remove_book(collection, &total, 1) == OK);
    CHECK(total == 2);
    CHECK(collection[0].id == 2 && collection[1].id == 3);
    CHECK(remove_book(collection, &total, 1) == ERR_NOT_FOUND);
}

static void test_collection_limit(void) {
    int total = MAX_BOOKS;
    Book b = new_book("X", "Y", 2000);
    CHECK(add_book(collection, &total, &b) == ERR_FULL);
    CHECK(total == MAX_BOOKS);
}

static void test_save_and_load(void) {
    const char *file = "test_library.dat";
    int total = fill();
    borrow_book(collection, total, 3);

    CHECK(save_books(file, collection, total) == 1);

    int total_read = -1;
    CHECK(load_books(file, loaded, &total_read) == 1);
    CHECK(total_read == 3);
    CHECK(strcmp(loaded[2].title, "Memórias Póstumas de Brás Cubas") == 0);
    CHECK(loaded[2].available == 0 && loaded[2].times_borrowed == 1);

    remove(file);
    CHECK(load_books(file, loaded, &total_read) == 0);
    CHECK(total_read == 0);
}

static void test_corrupted_file(void) {
    const char *file = "test_corrupted.dat";
    int total_read = -1;

    /* total bigger than the array */
    FILE *f = fopen(file, "wb");
    int fake = MAX_BOOKS * 50;
    fwrite(&fake, sizeof(int), 1, f);
    fclose(f);
    CHECK(load_books(file, loaded, &total_read) == -1);
    CHECK(total_read == 0);

    /* says it has 2 books but the file ends before that */
    f = fopen(file, "wb");
    int two = 2;
    fwrite(&two, sizeof(int), 1, f);
    fwrite(&collection[0], sizeof(Book), 1, f);
    fclose(f);
    CHECK(load_books(file, loaded, &total_read) == -1);

    remove(file);
}

static void test_column_counts_characters_not_bytes(void) {
    char buf[COLUMN_SIZE(10)];

    /* "ç" and "ã" take 2 bytes each, but count as 1 character */
    format_column(buf, "Ação", 6);
    CHECK(strcmp(buf, "Ação  ") == 0);

    /* cuts with "..." at the end, without splitting the "ó" in half */
    format_column(buf, "Memórias Póstumas", 8);
    CHECK(strcmp(buf, "Memór...") == 0);

    /* text with exactly the width isn't cut */
    format_column(buf, "Memórias", 8);
    CHECK(strcmp(buf, "Memórias") == 0);

    format_column(buf, "", 3);
    CHECK(strcmp(buf, "   ") == 0);

    /* text that ends in the middle of a character can't be read past the end */
    format_column(buf, "a\xc3", 4);
    CHECK(strcmp(buf, "a\xc3  ") == 0);
}

static void test_sort_orders(void) {
    int total = fill();
    Book d = new_book("anna karenina", "Leo Tolstoy", 1878);
    add_book(collection, &total, &d);
    const Book *out[MAX_BOOKS];

    sort_books(collection, total, ORDER_TITLE, out);
    /* lower case "anna" still comes first */
    CHECK(strcmp(out[0]->title, "anna karenina") == 0);
    CHECK(strcmp(out[1]->title, "Clean Code") == 0);

    sort_books(collection, total, ORDER_YEAR, out);
    CHECK(out[0]->year == 1878 && out[3]->year == 2008);

    /* same author: by title */
    sort_books(collection, total, ORDER_AUTHOR, out);
    CHECK(strcmp(out[0]->author, "Leo Tolstoy") == 0);
    CHECK(strcmp(out[1]->title, "Dom Casmurro") == 0);
    CHECK(strcmp(out[2]->title, "Memórias Póstumas de Brás Cubas") == 0);

    /* the collection itself isn't touched */
    sort_books(collection, total, ORDER_ID, out);
    CHECK(out[0] == &collection[0] && collection[3].id == 4);
}

static void test_export_csv(void) {
    const char *file = "test_export.csv";
    int total = fill();
    snprintf(collection[0].title, MAX_TITLE, "%s", "The \"Clean\" Code, 2nd");
    borrow_book(collection, total, 2);
    CHECK(export_csv(file, collection, total) == 1);

    char content[2048] = {0};
    FILE *f = fopen(file, "rb");
    size_t n = fread(content, 1, sizeof(content) - 1, f);
    fclose(f);
    remove(file);
    content[n] = '\0';

    CHECK(strncmp(content, "\xEF\xBB\xBFid,title,author", 18) == 0);
    /* quotes doubled and the comma stays inside the field */
    CHECK(strstr(content, "1,\"The \"\"Clean\"\" Code, 2nd\",\"Robert C. Martin\"") != NULL);
    CHECK(strstr(content, ",1899,borrowed,1\r\n") != NULL);
    CHECK(strstr(content, "Memórias Póstumas") != NULL);
    CHECK(export_csv("no/such/folder/x.csv", collection, total) == 0);
}

static void test_borrowed_books(void) {
    int total = fill();
    int results[MAX_BOOKS];
    CHECK(borrowed_books(collection, total, results) == 0);
    borrow_book(collection, total, collection[2].id);
    borrow_book(collection, total, collection[0].id);
    CHECK(borrowed_books(collection, total, results) == 2);
    CHECK(results[0] == 0 && results[1] == 2);
    return_book(collection, total, collection[0].id);
    CHECK(borrowed_books(collection, total, results) == 1);
    CHECK(results[0] == 2);
}

static void test_possible_copies(void) {
    int total = fill();
    int first[MAX_BOOKS], second[MAX_BOOKS];
    CHECK(possible_copies(collection, total, first, second) == 0);

    /* same book typed again in another case, without the accents and with a dot at the end */
    Book again = new_book("MEMORIAS postumas de Bras Cubas.", "machado de assis", 1881);
    add_book(collection, &total, &again);
    /* same title by someone else is a different book */
    Book other = new_book("Clean Code", "Someone Else", 2020);
    add_book(collection, &total, &other);
    Book third = new_book("Dom  Casmurro", "Machado de Assis", 1899);
    add_book(collection, &total, &third);

    CHECK(possible_copies(collection, total, first, second) == 2);
    CHECK(first[0] == 2 && second[0] == 3);
    CHECK(first[1] == 1 && second[1] == 5);
}

static void test_merge_books(void) {
    int total = fill();
    /* Dom Casmurro again, from a spreadsheet: this one has the ISBN and the genre */
    Book again = new_book("dom casmurro", "Machado de Assis", 1900);
    snprintf(again.isbn, MAX_ISBN, "978-8535917239");
    snprintf(again.genre, MAX_GENRE, "Literature");
    add_book(collection, &total, &again);
    int keep = collection[1].id, extra = collection[3].id;
    collection[1].times_borrowed = 4;
    borrow_book(collection, total, extra);

    CHECK(merge_books(collection, &total, keep, keep) == ERR_NOT_FOUND);
    CHECK(merge_books(collection, &total, keep, 999) == ERR_NOT_FOUND);
    CHECK(total == 4);

    CHECK(merge_books(collection, &total, keep, extra) == OK);
    CHECK(total == 3);
    CHECK(find_by_id(collection, total, extra) == NULL);
    const Book *b = find_by_id(collection, total, keep);
    CHECK(b != NULL && strcmp(b->title, "Dom Casmurro") == 0);
    CHECK(strcmp(b->isbn, "978-8535917239") == 0 && strcmp(b->genre, "Literature") == 0);
    CHECK(b->year == 1899);            /* what it already had stays */
    CHECK(b->times_borrowed == 5);     /* 4 + the one of the other */
    CHECK(b->available == 0);          /* someone still has it */

    /* both out with someone: two real copies */
    borrow_book(collection, total, collection[0].id);
    CHECK(merge_books(collection, &total, collection[0].id, keep) == ERR_BORROWED);
    CHECK(total == 3);

    /* the one that stays can come after the other in the list */
    return_book(collection, total, collection[0].id);
    int last = collection[2].id;
    CHECK(merge_books(collection, &total, last, collection[0].id) == OK);
    CHECK(total == 2 && collection[1].id == last && collection[1].times_borrowed == 1);
}

static void test_missing_details(void) {
    static const char *const isbns[] = {"978-0132350884", "978-8535917239", "85-359-0277-5"};
    int total = fill();
    int results[MAX_BOOKS];
    /* the samples here have no ISBN and no genre */
    CHECK(missing_fields(&collection[0]) == (MISSING_ISBN | MISSING_GENRE));
    for (int i = 0; i < total; i++) {
        snprintf(collection[i].isbn, MAX_ISBN, "%s", isbns[i]);
        snprintf(collection[i].genre, MAX_GENRE, "Novel");
    }
    CHECK(missing_details(collection, total, results) == 0);

    /* an imported line with just the title, and one with a genre of spaces */
    Book bare = new_book("Quincas Borba", "", 0);
    add_book(collection, &total, &bare);
    snprintf(collection[1].genre, MAX_GENRE, "   ");
    CHECK(missing_details(collection, total, results) == 2);
    CHECK(results[0] == 1 && results[1] == 3);
    CHECK(missing_fields(&collection[1]) == MISSING_GENRE);
    CHECK(missing_fields(&collection[3]) == (MISSING_AUTHOR | MISSING_ISBN | MISSING_GENRE | MISSING_YEAR));

    /* an ISBN with a digit typed wrong goes on the list too */
    snprintf(collection[0].isbn, MAX_ISBN, "978-0132350834");
    CHECK(missing_fields(&collection[0]) == WRONG_ISBN);
    CHECK(missing_details(collection, total, results) == 3);
}

static void test_isbn_looks_right(void) {
    CHECK(isbn_looks_right("978-0132350884"));
    CHECK(isbn_looks_right(" 978 0 13 235088 4 "));
    CHECK(isbn_looks_right("0132350882"));      /* the same book, the old 10 digit way */
    CHECK(isbn_looks_right("0-8044-2957-X"));
    CHECK(isbn_looks_right("080442957x"));

    CHECK(!isbn_looks_right("978-0132350834"));  /* one digit wrong */
    CHECK(!isbn_looks_right("978-0132358084"));  /* two swapped */
    CHECK(!isbn_looks_right("0132350883"));
    CHECK(!isbn_looks_right("978013235088"));    /* one short */
    CHECK(!isbn_looks_right("97801323508840"));
    CHECK(!isbn_looks_right("978-013235088X"));  /* X only ends the 10 digit one */
    CHECK(!isbn_looks_right("X132350882"));
    CHECK(!isbn_looks_right("unknown"));
    CHECK(!isbn_looks_right(""));
}

static void test_never_borrowed(void) {
    int total = fill();
    int results[MAX_BOOKS];
    CHECK(never_borrowed(collection, total, results) == total);
    /* oldest first */
    for (int i = 1; i < total; i++) CHECK(collection[results[i - 1]].year <= collection[results[i]].year);
    borrow_book(collection, total, collection[0].id);
    CHECK(never_borrowed(collection, total, results) == total - 1);
    /* once returned it was still borrowed once, so it stays off the list */
    return_book(collection, total, collection[0].id);
    CHECK(never_borrowed(collection, total, results) == total - 1);
    for (int i = 0; i < total - 1; i++) CHECK(results[i] != 0);
}

static void test_books_between(void) {
    int total = fill();
    int results[MAX_BOOKS];
    /* Clean Code is 2008, the two by Machado are 1899 and 1881 */
    CHECK(books_between(collection, total, 1800, 1900, results) == 2);
    CHECK(collection[results[0]].year == 1881 && collection[results[1]].year == 1899);
    /* both ends count, and the years can come the other way round */
    CHECK(books_between(collection, total, 2008, 1899, results) == 2);
    CHECK(collection[results[0]].year == 1899 && collection[results[1]].year == 2008);
    CHECK(books_between(collection, total, 1900, 2000, results) == 0);
}

static void test_suggest_book(void) {
    int total = fill();
    snprintf(collection[0].genre, MAX_GENRE, "Technology");
    snprintf(collection[1].genre, MAX_GENRE, "Literatura");
    snprintf(collection[2].genre, MAX_GENRE, "Literatura");
    collection[1].times_borrowed = 4;
    /* among the novels, the one borrowed less, whatever the luck */
    CHECK(suggest_book(collection, total, "literatura", 0) == 2);
    CHECK(suggest_book(collection, total, "LITERATURA", 7) == 2);
    /* borrowed right now: off the list, so the other one comes up */
    collection[2].available = 0;
    CHECK(suggest_book(collection, total, "literatura", 3) == 1);
    /* any genre: Clean Code was never borrowed, the novel 4 times */
    CHECK(suggest_book(collection, total, "", 5) == 0);
    /* a tie is broken by the luck number, negative ones too */
    collection[1].times_borrowed = 0;
    CHECK(suggest_book(collection, total, "", 0) == 0);
    CHECK(suggest_book(collection, total, "", 1) == 1);
    CHECK(suggest_book(collection, total, "", -1) == 1);
    CHECK(suggest_book(collection, total, "poetry", 0) == -1);
}

static void test_isbn_taken_skips_the_book_itself(void) {
    int total = fill();
    snprintf(collection[0].isbn, MAX_ISBN, "978-0132350884");
    snprintf(collection[1].isbn, MAX_ISBN, "978-8535917239");
    CHECK(isbn_taken(collection, total, "9780132350884", collection[0].id) == NULL);
    CHECK(isbn_taken(collection, total, "978 0132350884", collection[1].id) == &collection[0]);
    CHECK(isbn_taken(collection, total, "", collection[1].id) == NULL);
    CHECK(isbn_taken(collection, total, "123", collection[1].id) == NULL);
}

static void test_count_genres(void) {
    int total = fill();
    snprintf(collection[0].genre, MAX_GENRE, "Technology");
    snprintf(collection[1].genre, MAX_GENRE, "Literature");
    snprintf(collection[2].genre, MAX_GENRE, "literature");
    const char *genres[MAX_BOOKS];
    int counts[MAX_BOOKS];
    CHECK(count_genres(collection, total, genres, counts) == 2);
    CHECK(strcmp(genres[0], "Literature") == 0 && counts[0] == 2);
    CHECK(strcmp(genres[1], "Technology") == 0 && counts[1] == 1);
    collection[0].genre[0] = '\0';
    CHECK(count_genres(collection, total, genres, counts) == 1);
}

static void test_count_authors(void) {
    int total = fill();
    const char *authors[MAX_BOOKS];
    int counts[MAX_BOOKS];
    /* the two by Machado de Assis come first */
    CHECK(count_authors(collection, total, authors, counts) == 2);
    CHECK(strcmp(authors[0], "Machado de Assis") == 0 && counts[0] == 2);
    CHECK(strcmp(authors[1], "Robert C. Martin") == 0 && counts[1] == 1);
    /* case doesn't make it another author */
    snprintf(collection[2].author, MAX_AUTHOR, "MACHADO DE ASSIS");
    CHECK(count_authors(collection, total, authors, counts) == 2);
    CHECK(counts[0] == 2);
}

static void test_import_csv(void) {
    const char *file = "test_import.csv";
    int total = fill();
    snprintf(collection[0].isbn, MAX_ISBN, "%s", "9780132350884");
    FILE *f = fopen(file, "wb");
    /* columns in another order, some missing; a quoted comma, doubled quotes, an empty line */
    fputs("Year, Title ,Author,ISBN\n"
          "1949,1984,George Orwell,978-0451524935\n"
          ",\"\",Nobody,\n"
          "2008,\"Clean Code, again\",Someone,978-0132350884\n"
          "\n"
          "1954,\"The \"\"Lord\"\" of the Rings\",J. R. R. Tolkien,\r\n", f);
    fclose(f);

    int skipped = 0;
    CHECK(import_csv(file, collection, &total, &skipped) == 2);
    CHECK(skipped == 2);  /* no title, and the ISBN of Clean Code */
    CHECK(total == 5);
    CHECK(strcmp(collection[3].title, "1984") == 0 && collection[3].year == 1949 && collection[3].id == 4);
    CHECK(strcmp(collection[4].title, "The \"Lord\" of the Rings") == 0);
    CHECK(strcmp(collection[4].author, "J. R. R. Tolkien") == 0 && collection[4].available == 1);

    /* what export_csv writes comes back in */
    CHECK(export_csv(file, collection, total) == 1);
    int again = 0;
    CHECK(import_csv(file, loaded, &again, &skipped) == 5 && skipped == 0);
    CHECK(strcmp(loaded[2].title, "Memórias Póstumas de Brás Cubas") == 0 && loaded[2].year == 1881);

    f = fopen(file, "wb");
    fputs("name,author\nX,Y\n", f);
    fclose(f);
    CHECK(import_csv(file, loaded, &again, &skipped) == -1);
    remove(file);
    CHECK(import_csv("no/such/file.csv", loaded, &again, &skipped) == -1);
}

static void test_rename_genre(void) {
    int total = fill();
    snprintf(collection[0].genre, MAX_GENRE, "Tech");
    snprintf(collection[1].genre, MAX_GENRE, "romance");
    snprintf(collection[2].genre, MAX_GENRE, "Romançe");

    /* case and accents don't matter, only the genre that matches changes */
    CHECK(rename_genre(collection, total, "ROMANCE", "Novel") == 2);
    CHECK(strcmp(collection[1].genre, "Novel") == 0);
    CHECK(strcmp(collection[2].genre, "Novel") == 0);
    CHECK(strcmp(collection[0].genre, "Tech") == 0);

    /* merging into a genre that already exists */
    CHECK(rename_genre(collection, total, "novel", "Tech") == 2);
    const char *genres[MAX_BOOKS];
    int counts[MAX_BOOKS];
    CHECK(count_genres(collection, total, genres, counts) == 1 && counts[0] == 3);

    /* a genre nobody has, or an empty name, changes nothing */
    CHECK(rename_genre(collection, total, "Poetry", "Poems") == 0);
    CHECK(rename_genre(collection, total, "Tech", "") == 0);
    CHECK(rename_genre(collection, total, "", "Tech") == 0);
    CHECK(strcmp(collection[0].genre, "Tech") == 0);
}

static void test_genre_demand(void) {
    int total = fill();
    const char *genres[MAX_BOOKS];
    int counts[MAX_BOOKS], borrows[MAX_BOOKS], on_shelf[MAX_BOOKS];
    CHECK(genre_demand(collection, total, genres, counts, borrows, on_shelf) == 0);

    /* two literature books borrowed 6 times in all, one tech book borrowed 5: tech is the
     * one in demand, 5 a book against 3 */
    snprintf(collection[0].genre, MAX_GENRE, "Technology");
    snprintf(collection[1].genre, MAX_GENRE, "Fiction");
    snprintf(collection[2].genre, MAX_GENRE, "FICTION");
    collection[0].times_borrowed = 5;
    collection[0].available = 0;
    collection[1].times_borrowed = 6;
    CHECK(genre_demand(collection, total, genres, counts, borrows, on_shelf) == 2);
    CHECK(strcmp(genres[0], "Technology") == 0 && counts[0] == 1 && borrows[0] == 5 && on_shelf[0] == 0);
    CHECK(strcmp(genres[1], "Fiction") == 0 && counts[1] == 2 && borrows[1] == 6 && on_shelf[1] == 2);

    /* the same per book: the genre with more books first */
    collection[0].times_borrowed = 3;
    CHECK(genre_demand(collection, total, genres, counts, borrows, on_shelf) == 2);
    CHECK(strcmp(genres[0], "Fiction") == 0);
}

int main(void) {
    test_add_generates_ids();
    test_same_isbn_is_refused();
    test_search_is_case_insensitive();
    test_borrow_and_return();
    test_remove_keeps_order();
    test_collection_limit();
    test_save_and_load();
    test_corrupted_file();
    test_column_counts_characters_not_bytes();
    test_sort_orders();
    test_export_csv();
    test_borrowed_books();
    test_never_borrowed();
    test_possible_copies();
    test_merge_books();
    test_missing_details();
    test_isbn_looks_right();
    test_books_between();
    test_isbn_taken_skips_the_book_itself();
    test_suggest_book();
    test_count_genres();
    test_count_authors();
    test_import_csv();
    test_rename_genre();
    test_genre_demand();

    printf("\nResult: %d check(s) passed, %d failed.\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
