#include "library.h"

/* ---------- file ---------- */

/* .dat format: an int with the total and then the structs one after the other.
 * returns 1 if it loaded, 0 if the file doesn't exist and -1 if it's corrupted */
int load_books(const char *path, Book books[], int *total) {
    *total = 0;
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }

    int count;
    if (fread(&count, sizeof(int), 1, file) != 1 || count < 0 || count > MAX_BOOKS) {
        fclose(file);
        return -1;
    }

    if (fread(books, sizeof(Book), (size_t)count, file) != (size_t)count) {
        fclose(file);
        return -1;
    }

    fclose(file);
    *total = count;
    return 1;
}

int save_books(const char *path, const Book books[], int total) {
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        printf("Error: couldn't save the data.\n");
        return 0;
    }

    int ok = fwrite(&total, sizeof(int), 1, file) == 1
          && fwrite(books, sizeof(Book), (size_t)total, file) == (size_t)total;

    if (fclose(file) != 0) ok = 0;
    if (!ok) printf("Error: failed to write %s.\n", path);
    return ok;
}

/* ---------- operations ---------- */

/* copies *data into the collection with a new id (biggest id + 1).
 * returns the id, ERR_FULL or ERR_DUPLICATE (same ISBN as a book already there) */
/* text between quotes, with " written as "" (the CSV way) */
static void csv_text(FILE *f, const char *text) {
    fputc('"', f);
    for (; *text; text++) {
        if (*text == '"') fputc('"', f);
        fputc(*text, f);
    }
    fputc('"', f);
}

/* a spreadsheet-friendly copy of the collection. Returns 1 if it worked */
int export_csv(const char *path, const Book books[], int total) {
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;

    /* the BOM makes Excel read it as UTF-8, otherwise "Memórias" comes out broken */
    fputs("\xEF\xBB\xBF", f);
    fputs("id,title,author,isbn,genre,year,status,times_borrowed\r\n", f);
    for (int i = 0; i < total; i++) {
        const Book *b = &books[i];
        fprintf(f, "%d,", b->id);
        csv_text(f, b->title);
        fputc(',', f);
        csv_text(f, b->author);
        fputc(',', f);
        csv_text(f, b->isbn);
        fputc(',', f);
        csv_text(f, b->genre);
        fprintf(f, ",%d,%s,%d\r\n", b->year, b->available ? "available" : "borrowed", b->times_borrowed);
    }
    return fclose(f) == 0;
}

/* splits a CSV line in place: a comma between quotes stays in the field and "" is one quote.
 * Returns how many fields went into fields[] (at most max) */
static int csv_split(char *line, char *fields[], int max) {
    int count = 0;
    char *read = line, *write = line;
    while (count < max) {
        fields[count++] = write;
        int quoted = (*read == '"');
        if (quoted) read++;
        while (*read) {
            if (quoted && *read == '"') {
                if (read[1] == '"') { *write++ = '"'; read += 2; continue; }
                quoted = 0;
                read++;
                continue;
            }
            if (!quoted && *read == ',') break;
            *write++ = *read++;
        }
        int more = (*read == ',');
        *write++ = '\0';  /* write never gets ahead of read, so this is safe */
        if (!more) break;
        read++;
    }
    return count;
}

static char *trim(char *text) {
    while (isspace((unsigned char)*text)) text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) *--end = '\0';
    return text;
}

static int compare_ignore_case(const char *a, const char *b);

static int csv_column(char *names[], int count, const char *wanted) {
    for (int i = 0; i < count; i++) {
        if (compare_ignore_case(names[i], wanted) == 0) return i;
    }
    return -1;
}

static void csv_copy(char *dest, int size, char *fields[], int count, int column) {
    snprintf(dest, (size_t)size, "%s", column >= 0 && column < count ? fields[column] : "");
}

/* adds the books of a CSV with a header line. The file export_csv writes works, and so does
 * a sheet typed by hand with only some of the columns, in any order (title, author, isbn,
 * genre, year). Every book comes in as available, with a new id. Lines without a title or
 * with an ISBN the collection already has are skipped and counted in *skipped.
 * Returns how many were added, or -1 if the file can't be read or has no title column */
int import_csv(const char *path, Book books[], int *total, int *skipped) {
    enum { MAX_COLUMNS = 16 };
    char header[1024], line[2048];
    char *names[MAX_COLUMNS], *fields[MAX_COLUMNS];
    *skipped = 0;

    FILE *f = fopen(path, "rb");
    if (f == NULL) return -1;
    if (fgets(header, sizeof header, f) == NULL) {
        fclose(f);
        return -1;
    }
    char *start = header;
    if (strncmp(start, "\xEF\xBB\xBF", 3) == 0) start += 3;  /* the BOM Excel likes */
    start[strcspn(start, "\r\n")] = '\0';
    int columns = csv_split(start, names, MAX_COLUMNS);
    for (int i = 0; i < columns; i++) names[i] = trim(names[i]);

    int title = csv_column(names, columns, "title");
    int author = csv_column(names, columns, "author");
    int isbn = csv_column(names, columns, "isbn");
    int genre = csv_column(names, columns, "genre");
    int year = csv_column(names, columns, "year");
    if (title < 0) {
        fclose(f);
        return -1;
    }

    int added = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (trim(line)[0] == '\0') continue;  /* the empty line at the end of a sheet */
        int count = csv_split(line, fields, MAX_COLUMNS);
        for (int i = 0; i < count; i++) fields[i] = trim(fields[i]);

        Book b = {0};
        csv_copy(b.title, MAX_TITLE, fields, count, title);
        csv_copy(b.author, MAX_AUTHOR, fields, count, author);
        csv_copy(b.isbn, MAX_ISBN, fields, count, isbn);
        csv_copy(b.genre, MAX_GENRE, fields, count, genre);
        if (year >= 0 && year < count) b.year = atoi(fields[year]);

        if (b.title[0] == '\0' || add_book(books, total, &b) <= 0) {
            (*skipped)++;
            continue;
        }
        added++;
    }
    fclose(f);
    return added;
}

int add_book(Book books[], int *total, const Book *data) {
    if (*total >= MAX_BOOKS) {
        return ERR_FULL;
    }
    if (find_by_isbn(books, *total, data->isbn) != NULL) {
        return ERR_DUPLICATE;
    }

    int max_id = 0;
    for (int i = 0; i < *total; i++) {
        if (books[i].id > max_id) max_id = books[i].id;
    }

    Book *book = &books[*total];
    *book = *data;
    book->id = max_id + 1;
    book->available = 1;
    book->times_borrowed = 0;

    (*total)++;
    return book->id;
}

Book *find_by_id(Book books[], int total, int id) {
    for (int i = 0; i < total; i++) {
        if (books[i].id == id) {
            return &books[i];
        }
    }
    return NULL;
}

/* the same ISBN gets typed as 978-85-359-0277-1 or 9788535902771, so only digits and X count */
static void isbn_digits(char *dest, const char *isbn) {
    int n = 0;
    for (; *isbn && n < MAX_ISBN - 1; isbn++) {
        if (isdigit((unsigned char)*isbn) || toupper((unsigned char)*isbn) == 'X') {
            dest[n++] = (char)toupper((unsigned char)*isbn);
        }
    }
    dest[n] = '\0';
}

/* The last digit of an ISBN is worked out from the others, so one wrong digit or two swapped
 * ones almost always show. Takes the 13 digit kind and the older one of 10, where the last
 * can be an X (worth 10). Dashes and spaces don't matter, anything else does */
int isbn_looks_right(const char *isbn) {
    int digits[13], n = 0;
    for (; *isbn; isbn++) {
        unsigned char c = (unsigned char)*isbn;
        if (c == '-' || isspace(c)) continue;
        if (n == 13) return 0;
        if (isdigit(c)) digits[n++] = c - '0';
        else if (toupper(c) == 'X' && n == 9) digits[n++] = 10;
        else return 0;
    }

    int sum = 0;
    if (n == 10) {
        for (int i = 0; i < 10; i++) sum += digits[i] * (10 - i);
        return sum % 11 == 0;
    }
    if (n != 13 || digits[9] == 10) return 0;
    for (int i = 0; i < 13; i++) sum += digits[i] * (i % 2 ? 3 : 1);
    return sum % 10 == 0;
}

/* NULL when the ISBN is empty: books without one can't be compared */
Book *find_by_isbn(Book books[], int total, const char *isbn) {
    char wanted[MAX_ISBN], other[MAX_ISBN];
    isbn_digits(wanted, isbn);
    if (wanted[0] == '\0') return NULL;

    for (int i = 0; i < total; i++) {
        isbn_digits(other, books[i].isbn);
        if (strcmp(wanted, other) == 0) return &books[i];
    }
    return NULL;
}

/* case insensitive strstr */
/* another book (not except_id) that already has this ISBN, or NULL. Used when editing,
 * where the book being edited obviously has its own ISBN */
const Book *isbn_taken(const Book books[], int total, const char *isbn, int except_id) {
    char wanted[MAX_ISBN], other[MAX_ISBN];
    isbn_digits(wanted, isbn);
    if (wanted[0] == '\0') return NULL;
    for (int i = 0; i < total; i++) {
        isbn_digits(other, books[i].isbn);
        if (books[i].id != except_id && strcmp(wanted, other) == 0) return &books[i];
    }
    return NULL;
}

/* lower case with the accents of Portuguese (and a few more) taken off: "Memórias" and
 * "MEMORIAS" both become "memorias". In UTF-8 these letters are two bytes, 0xC3 and one
 * more, and that second byte says which letter it is (0x80-0x9F upper, 0xA0-0xBF lower) */
static void fold(char *dest, size_t size, const char *text) {
    static const char base[] = "aaaaaaaceeeeiiiidnooooo/ouuuuyps";
    size_t n = 0;
    for (const unsigned char *s = (const unsigned char *)text; *s && n + 1 < size; s++) {
        if (s[0] == 0xC3 && s[1] >= 0x80 && s[1] <= 0xBF) {
            dest[n++] = s[1] == 0xBF ? 'y' : base[(s[1] - 0x80) % 32];  /* 0xBF is ÿ, 0x9F is ß */
            s++;
        } else {
            dest[n++] = (char)tolower(*s);
        }
    }
    dest[n] = '\0';
}

int contains_ignore_case(const char *text, const char *term) {
    char t[MAX_TITLE * 2], p[MAX_TITLE * 2];
    fold(t, sizeof t, text);
    fold(p, sizeof p, term);
    return strstr(t, p) != NULL;
}

/* Cuts the text at `width` characters and pads it with spaces.
 * printf("%-35.35s") counts bytes, and in UTF-8 an "ó" takes 2: the table came out crooked
 * and a long title could get cut in the middle of an accented letter. Here I count
 * characters: every byte that isn't a continuation byte (10xxxxxx) starts a new character.
 * `dest` needs COLUMN_SIZE(width) bytes. */
/* counts characters, not bytes (the bytes 10xxxxxx continue a character) */
static int utf8_length(const char *text) {
    int count = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if ((*p & 0xC0) != 0x80) count++;
    }
    return count;
}

void format_column(char *dest, const char *text, int width) {
    const unsigned char *p = (const unsigned char *)text;
    int chars = 0;
    /* when the text doesn't fit, it ends in "..." so it's clear it was cut */
    int cut = width > 3 && utf8_length(text) > width;
    int limit = cut ? width - 3 : width;

    while (*p && chars < limit) {
        int bytes = *p >= 0xF0 ? 4 : *p >= 0xE0 ? 3 : *p >= 0xC0 ? 2 : 1;
        /* the *p in the loop avoids going past the end if the text ends in the middle of a character */
        for (int i = 0; i < bytes && *p; i++) *dest++ = (char)*p++;
        chars++;
    }
    if (cut) {
        memcpy(dest, "...", 3);
        dest += 3;
        chars += 3;
    }
    while (chars++ < width) *dest++ = ' ';
    *dest = '\0';
}

/* fills results[] with the indexes found and returns how many were found */
/* every word of the term somewhere in the text, in any order: "casmurro dom" and
 * "memorias bras" find the book, the way people half remember a title */
static int has_every_word(const char *text, const char *term) {
    char words[MAX_TITLE];
    snprintf(words, sizeof words, "%s", term);
    for (char *word = strtok(words, " \t"); word != NULL; word = strtok(NULL, " \t")) {
        if (!contains_ignore_case(text, word)) return 0;
    }
    return 1;
}

int search_books(const Book books[], int total, SearchField field,
                 const char *term, int results[]) {
    int count = 0;
    for (int i = 0; i < total; i++) {
        const char *text = field == FIELD_AUTHOR ? books[i].author
                         : field == FIELD_GENRE  ? books[i].genre
                         : books[i].title;
        if (has_every_word(text, term)) {
            results[count++] = i;
        }
    }
    return count;
}

/* like strcmp but A and a are the same letter */
static int compare_ignore_case(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

/* qsort has no room for an extra argument, so the order goes through this */
static SortOrder current_order;

static int compare_books(const void *x, const void *y) {
    const Book *a = *(const Book *const *)x;
    const Book *b = *(const Book *const *)y;
    int r = 0;
    switch (current_order) {
        case ORDER_TITLE:  r = compare_ignore_case(a->title, b->title); break;
        case ORDER_AUTHOR: r = compare_ignore_case(a->author, b->author); break;
        case ORDER_YEAR:   r = (a->year > b->year) - (a->year < b->year); break;
        case ORDER_ID:     break;
    }
    /* same author or year: by title, and the id as the last tie breaker
       so the result doesn't change between runs (qsort isn't stable) */
    if (r == 0 && (current_order == ORDER_AUTHOR || current_order == ORDER_YEAR)) r = compare_ignore_case(a->title, b->title);
    if (r == 0) r = a->id - b->id;
    return r;
}

/* fills out[] with pointers to the books in the order asked; books[] stays as it is */
void sort_books(const Book books[], int total, SortOrder order, const Book *out[]) {
    for (int i = 0; i < total; i++) out[i] = &books[i];
    current_order = order;
    qsort(out, (size_t)total, sizeof(out[0]), compare_books);
}

int remove_book(Book books[], int *total, int id) {
    for (int i = 0; i < *total; i++) {
        if (books[i].id == id) {
            if (!books[i].available) {
                return ERR_BORROWED;
            }
            /* moves the next ones one position back, keeping the order */
            memmove(&books[i], &books[i + 1], (size_t)(*total - i - 1) * sizeof(Book));
            (*total)--;
            return OK;
        }
    }
    return ERR_NOT_FOUND;
}

int borrow_book(Book books[], int total, int id) {
    Book *book = find_by_id(books, total, id);
    if (book == NULL) return ERR_NOT_FOUND;
    if (!book->available) return ERR_BORROWED;

    book->available = 0;
    book->times_borrowed++;
    return OK;
}

int return_book(Book books[], int total, int id) {
    Book *book = find_by_id(books, total, id);
    if (book == NULL) return ERR_NOT_FOUND;
    if (book->available) return ERR_AVAILABLE;

    book->available = 1;
    return OK;
}

/* ---------- screens ---------- */

/* asks when the ISBN looks mistyped. It can be kept: some books were printed with a wrong one */
static int keep_isbn(const char *isbn) {
    if (isbn_looks_right(isbn)) return 1;
    printf("%s doesn't look like a real ISBN, maybe a digit is wrong.\n", isbn);
    return read_int("1) Type it again  2) Keep it like this", 1, 2) == 2;
}

void screen_add(Book books[], int *total) {
    if (*total >= MAX_BOOKS) {
        printf("Library is full! Limit of %d books reached.\n", MAX_BOOKS);
        return;
    }

    Book data = {0};
    printf("\n--- ADD BOOK ---\n");
    do {
        read_string("Title", data.title, MAX_TITLE);
    } while (data.title[0] == '\0');
    read_string("Author", data.author, MAX_AUTHOR);
    /* checked right away: it used to ask the genre and the year and only then say the
     * ISBN was taken, throwing away everything typed */
    for (;;) {
        read_string("ISBN (Enter to skip)", data.isbn, MAX_ISBN);
        const Book *same = find_by_isbn(books, *total, data.isbn);
        if (same != NULL) {
            printf("There's already a book with this ISBN: [%d] %s. Type another one.\n", same->id, same->title);
            continue;
        }
        if (data.isbn[0] == '\0' || keep_isbn(data.isbn)) break;
    }
    read_string("Genre", data.genre, MAX_GENRE);
    data.year = read_int("Publication year", 1000, 2100);

    int id = add_book(books, total, &data);
    save_books(DB_FILE, books, *total);
    printf("\nBook added! ID: %d\n", id);
}

/* shows the current value and reads the new one; Enter keeps it. The read is already
 * limited to `size`, so the text always fits in the destination. */
static void edit_field(const char *current_label, const char *new_label,
                       char *dest, int size) {
    char input[MAX_TITLE];
    printf("%s: %s\n", current_label, dest);
    read_string(new_label, input, size);
    if (input[0]) memcpy(dest, input, strlen(input) + 1);
}

void screen_edit(Book books[], int total) {
    int id = read_int("ID of the book to edit", 1, 99999);
    Book *book = find_by_id(books, total, id);
    if (book == NULL) {
        printf("Book with ID %d not found.\n", id);
        return;
    }

    char input[8];
    printf("\n--- EDIT BOOK %d --- (Enter keeps the current value)\n", id);

    edit_field("Current title", "New title", book->title, MAX_TITLE);
    edit_field("Current author", "New author", book->author, MAX_AUTHOR);
    /* the ISBN is checked before it's kept: editing used to let two books share one */
    char isbn[MAX_ISBN];
    printf("Current ISBN: %s\n", book->isbn);
    do {
        read_string("New ISBN", isbn, MAX_ISBN);
    } while (isbn[0] && !keep_isbn(isbn));
    if (isbn[0]) {
        const Book *other = isbn_taken(books, total, isbn, book->id);
        if (other != NULL) {
            printf("[%d] %s already has this ISBN, kept %s.\n", other->id, other->title, book->isbn);
        } else {
            memcpy(book->isbn, isbn, strlen(isbn) + 1);
        }
    }
    edit_field("Current genre", "New genre", book->genre, MAX_GENRE);

    printf("Current year: %d\n", book->year);
    read_string("New year", input, (int)sizeof(input));
    if (input[0]) {
        int year = atoi(input);
        if (year >= 1000 && year <= 2100) book->year = year;
        else printf("Invalid year, kept %d.\n", book->year);
    }

    save_books(DB_FILE, books, total);
    printf("Book updated!\n");
}

void list_books(const Book books[], int total, SortOrder order) {
    if (total == 0) {
        printf("\nNo books yet.\n");
        return;
    }

    char title[COLUMN_SIZE(35)], author[COLUMN_SIZE(20)], genre[COLUMN_SIZE(12)];

    printf("\n%-4s  %-35s  %-20s  %-4s  %-12s  %s\n", "ID", "Title", "Author", "Year", "Genre", "Status");
    printf("%s\n", "----------------------------------------------------------------------------------------------");

    const Book *sorted[MAX_BOOKS];
    sort_books(books, total, order, sorted);

    for (int i = 0; i < total; i++) {
        const Book *b = sorted[i];
        format_column(title, b->title, 35);
        format_column(author, b->author, 20);
        format_column(genre, b->genre, 12);
        printf("%-4d  %s  %s  %-4d  %s  %s\n",
               b->id, title, author, b->year, genre,
               b->available ? "Available" : "Borrowed");
    }

    printf("\nTotal: %d book(s)\n", total);
}

/* ---------- reports ---------- */

void report_available(const Book books[], int total) {
    int count = 0;
    printf("\n--- AVAILABLE BOOKS ---\n");
    for (int i = 0; i < total; i++) {
        if (books[i].available) {
            printf("  [%d] %s - %s (%d)\n",
                   books[i].id, books[i].title,
                   books[i].author, books[i].year);
            count++;
        }
    }
    printf("\nAvailable: %d of %d\n", count, total);
}

/* qsort gets pointers to the elements; here each element is already a Book* */
/* positions of the books that are out right now, in the collection's order */
int borrowed_books(const Book books[], int total, int results[]) {
    int count = 0;
    for (int i = 0; i < total; i++) {
        if (!books[i].available) results[count++] = i;
    }
    return count;
}

/* insertion sort by year: a few hundred books at most, and it keeps ties in ID order */
static void sort_by_year(const Book books[], int results[], int count) {
    for (int i = 1; i < count; i++) {
        int current = results[i];
        int j = i - 1;
        while (j >= 0 && books[results[j]].year > books[current].year) {
            results[j + 1] = results[j];
            j--;
        }
        results[j + 1] = current;
    }
}

/* the books nobody took home yet, oldest first: the ones to show off or give away */
int never_borrowed(const Book books[], int total, int results[]) {
    int count = 0;
    for (int i = 0; i < total; i++) {
        if (books[i].times_borrowed == 0 && books[i].available) results[count++] = i;
    }
    sort_by_year(books, results, count);
    return count;
}

/* title or author without case, accents, spaces and punctuation: "Dom Casmurro",
 * "dom casmurro." and "Dom  Casmurro" all become "domcasmurro" */
static void squeeze(char *dest, size_t size, const char *text) {
    char folded[MAX_TITLE * 2];
    fold(folded, sizeof folded, text);
    size_t n = 0;
    for (const char *p = folded; *p && n + 1 < size; p++) {
        if (isalnum((unsigned char)*p)) dest[n++] = *p;
    }
    dest[n] = '\0';
}

/* Books that look like the same one entered twice: same title and same author, ignoring
 * case, accents and punctuation. The ISBN check doesn't catch these when one of them came
 * without ISBN (an import from a spreadsheet, usually). Each later book is paired with the
 * first one it matches, first[k] and second[k] are indexes; returns how many pairs */
int possible_copies(const Book books[], int total, int first[], int second[]) {
    static char titles[MAX_BOOKS][MAX_TITLE], authors[MAX_BOOKS][MAX_AUTHOR];
    int count = 0;
    for (int i = 0; i < total; i++) {
        squeeze(titles[i], sizeof titles[i], books[i].title);
        squeeze(authors[i], sizeof authors[i], books[i].author);
        for (int j = 0; j < i; j++) {
            if (strcmp(titles[i], titles[j]) == 0 && strcmp(authors[i], authors[j]) == 0) {
                first[count] = j;
                second[count] = i;
                count++;
                break;
            }
        }
    }
    return count;
}

/* which details a book doesn't have. A blank (only spaces) counts as missing too */
static int blank(const char *text) {
    while (*text) {
        if (!isspace((unsigned char)*text)) return 0;
        text++;
    }
    return 1;
}

/* Turns the same book typed twice into one. The one that stays gets what it was missing from
 * the other (author, ISBN, genre, year) and the borrows of both, which removing one by hand
 * would lose. If either is out with someone, the one that stays is borrowed. With both out
 * there really are two copies, so it's refused */
int merge_books(Book books[], int *total, int keep_id, int extra_id) {
    Book *keep = find_by_id(books, *total, keep_id);
    Book *extra = find_by_id(books, *total, extra_id);
    if (keep == NULL || extra == NULL || keep == extra) return ERR_NOT_FOUND;
    if (!keep->available && !extra->available) return ERR_BORROWED;

    if (blank(keep->author)) memcpy(keep->author, extra->author, sizeof keep->author);
    if (blank(keep->isbn))   memcpy(keep->isbn, extra->isbn, sizeof keep->isbn);
    if (blank(keep->genre))  memcpy(keep->genre, extra->genre, sizeof keep->genre);
    if (keep->year <= 0)     keep->year = extra->year;
    keep->times_borrowed += extra->times_borrowed;
    if (!extra->available) {
        keep->available = 0;
        extra->available = 1;   /* remove_book refuses a borrowed one */
    }
    return remove_book(books, total, extra_id);
}

int missing_fields(const Book *book) {
    int missing = 0;
    if (blank(book->author)) missing |= MISSING_AUTHOR;
    if (blank(book->isbn))   missing |= MISSING_ISBN;
    else if (!isbn_looks_right(book->isbn)) missing |= WRONG_ISBN;
    if (blank(book->genre))  missing |= MISSING_GENRE;
    if (book->year <= 0)     missing |= MISSING_YEAR;
    return missing;
}

/*
 * The books with something left empty or an ISBN with a typo, in ID order. After importing a spreadsheet where only
 * the title was filled in, this is the list of what still needs to be typed (option 5).
 */
int missing_details(const Book books[], int total, int results[]) {
    int count = 0;
    for (int i = 0; i < total; i++) {
        if (missing_fields(&books[i])) results[count++] = i;
    }
    return count;
}

/* the books published from one year to another (both included), oldest first, for things
 * like "what do we have from the 1800s". The years can come in either order */
int books_between(const Book books[], int total, int from, int to, int results[]) {
    if (from > to) {
        int swap = from;
        from = to;
        to = swap;
    }
    int count = 0;
    for (int i = 0; i < total; i++) {
        if (books[i].year >= from && books[i].year <= to) results[count++] = i;
    }
    sort_by_year(books, results, count);
    return count;
}

/*
 * "Something to read": one book that's on the shelf now, from the genre typed (any genre
 * when it's empty). Among those, the ones borrowed the fewest times come first, so it
 * doesn't keep offering the same famous book. `lucky` is a random number from the caller,
 * which keeps this function testable. Returns the index, or -1 when nothing fits.
 */
int suggest_book(const Book books[], int total, const char *genre, int lucky) {
    int least = -1;
    for (int i = 0; i < total; i++) {
        if (!books[i].available) continue;
        if (genre[0] != '\0' && !contains_ignore_case(books[i].genre, genre)) continue;
        if (least < 0 || books[i].times_borrowed < least) least = books[i].times_borrowed;
    }
    if (least < 0) return -1;
    int picks[MAX_BOOKS];
    int count = 0;
    for (int i = 0; i < total; i++) {
        if (!books[i].available || books[i].times_borrowed != least) continue;
        if (genre[0] != '\0' && !contains_ignore_case(books[i].genre, genre)) continue;
        picks[count++] = i;
    }
    return picks[(unsigned)lucky % (unsigned)count];
}

void report_borrowed(const Book books[], int total) {
    int results[MAX_BOOKS];
    int count = borrowed_books(books, total, results);
    printf("\n--- BORROWED BOOKS ---\n");
    for (int i = 0; i < count; i++) {
        const Book *b = &books[results[i]];
        printf("  [%d] %s - %s\n", b->id, b->title, b->author);
    }
    if (count == 0) printf("  Every book is on the shelf.\n");
    printf("\nBorrowed: %d of %d\n", count, total);
}

static int compare_borrows(const void *a, const void *b) {
    const Book *ba = *(const Book *const *)a;
    const Book *bb = *(const Book *const *)b;
    return bb->times_borrowed - ba->times_borrowed;
}

void report_most_borrowed(const Book books[], int total) {
    if (total == 0) { printf("No books yet.\n"); return; }

    /* sorts an array of pointers so the structs don't get copied around */
    const Book *sorted[MAX_BOOKS];
    for (int i = 0; i < total; i++) sorted[i] = &books[i];
    qsort(sorted, (size_t)total, sizeof(sorted[0]), compare_borrows);

    /* books nobody borrowed yet aren't a ranking, they just filled the list with 0x */
    int limit = 0;
    while (limit < total && limit < 5 && sorted[limit]->times_borrowed > 0) limit++;
    if (limit == 0) { printf("\nNo book was borrowed yet.\n"); return; }

    printf("\n--- TOP %d MOST BORROWED ---\n", limit);
    for (int i = 0; i < limit; i++) {
        printf("  %d. [%dx] %s - %s\n",
               i + 1, sorted[i]->times_borrowed,
               sorted[i]->title, sorted[i]->author);
    }

    /* the other end of the ranking, up to 5, so a long collection doesn't scroll away */
    int idle[MAX_BOOKS];
    int count = never_borrowed(books, total, idle);
    if (count == 0) return;
    printf("\n--- NEVER BORROWED (%d) ---\n", count);
    for (int i = 0; i < count && i < 5; i++) {
        const Book *b = &books[idle[i]];
        printf("  [%d] %s - %s (%d)\n", b->id, b->title, b->author, b->year);
    }
    if (count > 5) printf("  ... and %d more\n", count - 5);
}

static const char *genre_of(const Book *b)  { return b->genre; }
static const char *author_of(const Book *b) { return b->author; }

/* how many books have each value of a field, most first. "Fantasy" and "fantasy" are the
 * same, written the way it first showed up; an empty field isn't counted. Ties keep the
 * order they first showed up in. Returns how many went into names[] and counts[] */
static int count_by(const Book books[], int total, const char *(*field)(const Book *),
                    const char *names[], int counts[]) {
    int found = 0;
    for (int i = 0; i < total; i++) {
        const char *value = field(&books[i]);
        if (value[0] == '\0') continue;
        int g = 0;
        while (g < found && compare_ignore_case(names[g], value) != 0) g++;
        if (g == found) {
            names[found] = value;
            counts[found++] = 0;
        }
        counts[g]++;
    }
    /* a few dozen names at most, so a simple insertion sort is plenty */
    for (int i = 1; i < found; i++) {
        for (int j = i; j > 0 && counts[j] > counts[j - 1]; j--) {
            int c = counts[j]; counts[j] = counts[j - 1]; counts[j - 1] = c;
            const char *n = names[j]; names[j] = names[j - 1]; names[j - 1] = n;
        }
    }
    return found;
}

int count_genres(const Book books[], int total, const char *genres[], int counts[]) {
    return count_by(books, total, genre_of, genres, counts);
}

/* the authors the collection has the most books by, for the summary */
int count_authors(const Book books[], int total, const char *authors[], int counts[]) {
    return count_by(books, total, author_of, authors, counts);
}

/* How wanted each genre is: its books, how many times they were borrowed in all and how many
 * are on the shelf now. Sorted by borrows per book, because a genre with 50 books wins on
 * the plain total even when nobody cares much for any of them. Ties keep the bigger genre
 * first. Returns how many genres */
int genre_demand(const Book books[], int total, const char *genres[], int counts[], int borrows[], int on_shelf[]) {
    int found = count_genres(books, total, genres, counts);
    for (int g = 0; g < found; g++) {
        borrows[g] = on_shelf[g] = 0;
        for (int i = 0; i < total; i++) {
            /* the same comparison count_genres uses, or the borrows wouldn't match the books */
            if (compare_ignore_case(genres[g], books[i].genre) != 0) continue;
            borrows[g] += books[i].times_borrowed;
            if (books[i].available) on_shelf[g]++;
        }
    }
    /* insertion sort, the four arrays move together. a/b > c/d as a*d > c*b, without floats */
    for (int g = 1; g < found; g++) {
        for (int j = g; j > 0 && (long long)borrows[j] * counts[j - 1] > (long long)borrows[j - 1] * counts[j]; j--) {
            const char *name = genres[j]; genres[j] = genres[j - 1]; genres[j - 1] = name;
            int n = counts[j];   counts[j] = counts[j - 1];     counts[j - 1] = n;
            n = borrows[j];      borrows[j] = borrows[j - 1];   borrows[j - 1] = n;
            n = on_shelf[j];     on_shelf[j] = on_shelf[j - 1]; on_shelf[j - 1] = n;
        }
    }
    return found;
}

/* Every book in genre `from` goes to `to`. "Romance", "romance" and "Romançe" count as the
 * same genre, so after an import the spelling can be fixed for all of them at once, or two
 * genres merged ("Sci-fi" into "Science Fiction"). Returns how many books changed */
int rename_genre(Book books[], int total, const char *from, const char *to) {
    char wanted[MAX_GENRE * 2], current[MAX_GENRE * 2];
    fold(wanted, sizeof wanted, from);
    if (wanted[0] == '\0' || to[0] == '\0') return 0;
    int changed = 0;
    for (int i = 0; i < total; i++) {
        fold(current, sizeof current, books[i].genre);
        if (strcmp(current, wanted) != 0) continue;
        snprintf(books[i].genre, MAX_GENRE, "%s", to);
        changed++;
    }
    return changed;
}

void report_summary(const Book books[], int total) {
    int borrowed = 0, total_borrows = 0;
    int oldest = -1;
    for (int i = 0; i < total; i++) {
        if (!books[i].available) borrowed++;
        total_borrows += books[i].times_borrowed;
        if (oldest < 0 || books[i].year < books[oldest].year) {
            oldest = i;
        }
    }

    printf("\n--- COLLECTION SUMMARY ---\n");
    printf("  Books:                  %d\n", total);
    printf("  Available:              %d\n", total - borrowed);
    printf("  Borrowed now:           %d\n", borrowed);
    printf("  Borrows (all time):     %d\n", total_borrows);
    if (oldest >= 0) {
        printf("  Oldest:                 %s (%d)\n",
               books[oldest].title, books[oldest].year);
    }

    const char *genres[MAX_BOOKS];
    int counts[MAX_BOOKS];
    int found = count_genres(books, total, genres, counts);
    if (found > 0) {
        printf("  By genre:\n");
        for (int i = 0; i < found && i < 5; i++) printf("    %-22s %d\n", genres[i], counts[i]);
        if (found > 5) printf("    ... and %d more\n", found - 5);
    }

    /* only authors with more than one book: a list of everyone with 1 says nothing */
    const char *authors[MAX_BOOKS];
    int books_by[MAX_BOOKS];
    int authors_found = count_authors(books, total, authors, books_by);
    if (authors_found > 0 && books_by[0] > 1) {
        printf("  Most books by:\n");
        for (int i = 0; i < authors_found && i < 3 && books_by[i] > 1; i++) {
            printf("    %-22s %d\n", authors[i], books_by[i]);
        }
    }
}

/* ---------- input ---------- */

/* Ctrl+D / Ctrl+Z: quits instead of reading forever */
static void end_of_input(void) {
    printf("\nInput closed. The data is already saved. Bye!\n");
    exit(0);
}

void clear_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

int read_int(const char *prompt, int min, int max) {
    int value;
    for (;;) {
        printf("%s (%d-%d): ", prompt, min, max);
        int got = scanf("%d", &value);
        if (got == EOF) end_of_input();
        clear_buffer();
        if (got == 1 && value >= min && value <= max) return value;
        printf("Invalid input. ");
    }
}

void read_string(const char *prompt, char *dest, int size) {
    printf("%s: ", prompt);
    if (fgets(dest, size, stdin) == NULL) end_of_input();

    size_t len = strcspn(dest, "\n");
    if (dest[len] == '\n') {
        dest[len] = '\0';
    } else {
        /* line longer than the buffer: throw the rest away so it doesn't fall into the next prompt */
        clear_buffer();
    }
}

void wait_enter(void) {
    printf("\nPress Enter to continue...");
    int c = getchar();
    if (c == EOF) end_of_input();
    if (c != '\n') clear_buffer();
}
