# Plagiarism Checker Using KMP and Boyer-Moore

This is an improved C implementation of the project described in the PDFs. The original code demonstrated keyword matching on a hard-coded string; this version works as a small command-line plagiarism checker.

## What It Does

- Reads one student submission and one or more source files.
- Normalizes text by lowercasing, removing punctuation, and collapsing spaces.
- Splits the student text into word n-grams.
- Searches every n-gram inside each source using both KMP and Boyer-Moore.
- Reports similarity percentage, matched n-gram count, and runtime for both algorithms.

## Build

```sh
make
```

## Run

```sh
./plagiarism_checker -n 5 samples/student_submission.txt samples/source_article.txt samples/source_unrelated.txt
```

The `-n` option controls how many words are used per matching block. A value of `5` is a good default for exact-match plagiarism demos because it avoids counting tiny accidental matches.

## Example Output

```text
=== Plagiarism Checker: KMP vs Boyer-Moore ===
Student file : samples/student_submission.txt
Words        : 31
N-gram size  : 5
Total n-grams: 27

Source                          KMP %       BM %    Matches       KMP ms        BM ms
--------------------------------------------------------------------------------
samples/source_article.txt      33.33%     33.33%          9        0.049        0.014
samples/source_unrelated.txt     0.00%      0.00%          0        0.041        0.008
--------------------------------------------------------------------------------
Average similarity: KMP 16.67% | Boyer-Moore 16.67%
Total runtime     : KMP 0.090 ms | Boyer-Moore 0.022 ms
```

## Project Notes

KMP gives stable linear-time matching by using an LPS prefix table. Boyer-Moore often runs faster in practice because the bad-character rule lets it skip larger parts of the text. This implementation keeps the project transparent and easy to explain for Design and Analysis of Algorithms coursework.

## Limitations

This checker detects exact normalized text reuse. It does not detect paraphrasing, synonyms, changed sentence order, or semantic similarity. Those would require techniques such as shingling, rolling hashes, LSH, or sentence embeddings.
