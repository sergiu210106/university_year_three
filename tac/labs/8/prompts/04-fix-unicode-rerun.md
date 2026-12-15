# Prompt 04-fix-unicode-rerun

Sent with `claude -p` (2.1.347 (Claude Code)), 2026-12-15T08:24:23+02:00.
Session: `2277d659-cc64-4ea1-b96a-cd8d3d674726`
Model: claude-opus-5-5; turns: 6; duration: 20 s; cost: this prompt $1.92; session so far $11.21

Note: the same text as `02-fix-unicode`, sent again in the same session because that run lost
its reply to the usage limit. genai/ was identical before and after (checksums).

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

**I changed nothing this time: both bugs are already fixed in this directory.** Your message is word for word the report you sent before that fix, so I think it was either resent or the results come from an older build. I can't run anything here, so I checked by reading the files.

**What's on disk**
- `util.c` no longer contains `iswalpha`, `iswprint`, `setlocale` or their includes. All four classification functions read only `unicode_tables.h`.
- `unicode_tables.h` exists, and its header comment says Python 3.14.4, Unicode 16.0.0, which is your reference.
- The `Makefile` lists the header as a dependency. `util.o` and `minidsl` are newer than both `util.c` and the header, so this binary appears to include the fix.

**Your examples, looked up in the generated tables**

| Code point | In the tables | Result |
|---|---|---|
| U+216B `Ⅻ`, U+0345, U+0903, U+24B6, U+1885 | not alpha, not digit | `Caracter invalid …`, as in Python |
| U+0890, U+0891 | not printable (ranges go from U+088E to U+0897) | escaped as `'\u0890'`, `'\u0891'` |
| U+1ACF to U+1AD2 | not printable (ranges go from U+1ACE to U+1B00) | escaped as `\u1acf` to `\u1ad2` |

**To confirm**, do a clean rebuild in `labs/8/genai` and repeat the full code point run with that binary:
```
make clean && make
```
I expect 0 differences. If you still see 6,536, the test is probably running a different copy of `minidsl`. If you get any other non-zero number, send me a few of the differing code points and I'll look into it.
