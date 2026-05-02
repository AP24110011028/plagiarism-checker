# Improvements Made

- Replaced the hard-coded demo string with real file input.
- Added preprocessing so matching is case-insensitive and punctuation-insensitive.
- Added n-gram based plagiarism scoring instead of only keyword counting.
- Preserved both KMP and Boyer-Moore implementations for algorithm comparison.
- Added runtime measurement for both algorithms.
- Added sample files for quick testing.
- Added a Makefile and usage documentation.

## Suggested Report Update

The implementation section can now say:

> The system accepts a student submission and multiple source documents as input. After normalization, the student submission is divided into fixed-size word n-grams. Each n-gram is searched in every source document using both KMP and Boyer-Moore. The final similarity score is calculated as matched n-grams divided by total n-grams, multiplied by 100.

This is stronger than the earlier version because it demonstrates document-level checking rather than only keyword lookup.
