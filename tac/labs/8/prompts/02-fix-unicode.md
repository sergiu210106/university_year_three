# Prompt 02-fix-unicode

Sent with `claude -p` (2.1.346 (Claude Code)), 2026-12-14T10:50:36+02:00.
Session: `2277d659-cc64-4ea1-b96a-cd8d3d674726`
Model: claude-opus-5-5; turns: 9; duration: 73 s; cost: this prompt $0.51; session so far $7.15

**The run ended with an error (see the reply); the files in genai/ may be partly edited.**

Note (checked afterwards): the account's usage limit hit at 10:51:48, after the last edit had
been applied. Only the final reply was lost, and the fix in genai/ was complete. See
`02b-continue.md`, which made no further edits.

## Prompt (as sent; included files shown by name)

````text
I compiled and tested your translation. It builds without warnings, and on our test
corpus, 4000 fuzzed programs, programs with 1,000,000 statements and 100,000 nested
blocks, it is byte-for-byte identical to the Python program, with no AddressSanitizer
or UBSan reports. Thank you.

We then ran every Unicode code point from U+0080 to U+10FFFF (surrogates excluded),
one per line, through both programs. 6,536 of 1,111,936 code points give a different
lexical error. The reference is Python 3.14.4, whose unicodedata version is 16.0.0; the C
program was built with glibc 2.43 (the result is the same with LC_ALL=C).

Bug 1: py_isalpha() is not Python's str.isalpha(). Python's isalpha() is true only
for the general categories Lu, Ll, Lt, Lm, Lo. glibc's iswalpha() also accepts nonspacing
and spacing marks (Mn, Mc), letter numbers (Nl), some symbols (So) and code points that
are unassigned in Unicode 16.0 but assigned in glibc's newer tables. Such a character
then goes to the identifier automaton instead of being an invalid character:

    input line: SET x = Ⅻ        (U+216B ROMAN NUMERAL TWELVE, Nl)
    Python:     Caracter invalid 'Ⅻ' la linia 1
    C:          Token invalid la pozitia 8, linia 1

    Other examples: U+0345 (Mn), U+0903 (Mc), U+24B6 CIRCLED LATIN CAPITAL LETTER A (So),
    U+1885 (Mn). Differing code points by category of the expected result:
    Cn 4672, Mn 927, Mc 438, Nl 236, So 130.

Bug 2: py_isprintable() is not Python's str.isprintable(), so repr() differs. For
133 code points (for example U+0890 and U+0891, Cf, and U+1ACF..U+1AD2, unassigned
in Unicode 16.0), Python escapes the character and C prints it raw:

    Python: Caracter invalid '࢐' la linia 1
    C:      Caracter invalid '<the raw U+0890 character>' la linia 1

Please fix both so that the result no longer depends on the C library or the locale:
the classification (isspace, isalpha, isdigit, isprintable) must follow exactly the
Unicode database that Python uses. You have no shell, so you cannot run Python yourself:
write a small Python script gen_unicode_tables.py (standard library only) that generates
a C header with the needed range tables from Python's unicodedata/str methods, and
change util.c to use that header instead of iswalpha/iswprint/setlocale. I will run the
script with the reference Python and add the generated header next to your files.
Update the Makefile if needed. Do not change anything else.
````

## Reply

You've hit your 5-hour limit · resets 12:40pm (Europe/Bucharest) · out of usage credits
