# Library Manager

![Tests](https://github.com/ViniciuscLemos/library-manager-c/actions/workflows/tests.yml/badge.svg)

A library system for the terminal, written in C. You can add, edit, search and remove books, keep track of who borrowed what and see a few reports.

The data is saved to a binary file (`library.dat`) using `fwrite`/`fread`.

## Building

You need gcc (on Windows I recommend MSYS2 or WSL).

```bash
make
./library
```

Or without make:

```bash
gcc -Wall -Wextra -std=c17 -o library src/main.c src/library.c
```

Tests:

```bash
make test
```

## What's in the menu

- add, edit and remove books (a second book with the same ISBN is refused, with or without the dashes, when adding or editing, one with a mistyped digit is noticed, and removing shows the title and asks first)
- list all books, by id, title, author or year (title and author ignore upper/lower case)
- the books from a period (from one year to another, oldest first)
- search by title, author or genre (ignoring case and accents, so "memorias" finds "Memórias", and with the words in any order, so "casmurro dom" finds "Dom Casmurro"), or find one book by its ISBN
- borrow and return
- same book twice?: books with the same title and author (ignoring case, accents and punctuation), which the ISBN check misses when one of them has no ISBN, like after importing a spreadsheet. A pair that was typed twice can be merged on the spot: one book stays, with the details it was missing filled in from the other and the borrows of both added up (removing one by hand would lose those). If both are borrowed at the moment there really are two copies, so it doesn't merge them
- books missing details: the ones with no author, ISBN, genre or year, saying which, so after importing a spreadsheet with only the titles there's a list of what's left to fill in. An ISBN that can't be right is listed too: its last digit is calculated from the others, so a wrong digit or two swapped ones show up. When adding or editing it asks to type it again, but lets you keep it, since a few books really were printed with a wrong one
- rename a genre: shows the genres with how many books each, then renames one in every book at once (ignoring case and accents), so "romance", "Romance" and "Romançe" from an import become one, and typing a genre that already exists merges the two
- genres by demand: how many times each genre was borrowed for the books it has, most wanted first, and which ones have nothing on the shelf right now, to know what to buy next (by plain total, the genre with the most books always wins)
- something to read: one book on the shelf now, from a genre or any, picked at random among the ones borrowed the fewest times, so it doesn't keep offering the same famous book
- reports: available books, borrowed books, the 5 most borrowed (and the ones never borrowed, oldest first) and a summary of the collection (with how many books each genre has, and the authors it has the most books by)
- export everything to `library.csv`, which opens straight in Excel or Google Sheets (with the accents right)
- import books from a CSV: the exported file, or a list typed in a spreadsheet with a header line (only `title` is required; `author`, `isbn`, `genre` and `year` in any order). Lines without a title or with an ISBN already in the collection are skipped and counted

The first time it runs, it already adds 3 sample books.

## What it looks like

Listing the books and the collection summary:

![The menu, the book list and the summary in the terminal](docs/screenshot.png)

This table gave me some work. `printf("%-35.35s")` aligns by counting bytes, but in UTF-8 letters like "á" and "ê" take 2 bytes. Because of that, every row with an accented title (like "Memórias Póstumas de Brás Cubas") came out shorter than the others, and when the title went over the limit it could get cut in the middle of a letter, showing a broken character. Now text that doesn't fit ends in `...`. I wrote `format_column`, which counts characters instead of bytes (every byte that doesn't start with `10` in binary starts a new character). The tests even cover a text that ends in the middle of a character, and in CI they run with AddressSanitizer to make sure nothing is read outside the memory.

## Files

```
src/main.c          menu
src/library.c       the system's functions
src/library.h       Book struct and declarations
tests/              tests
Makefile
```
