#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    char *text;
    size_t *starts;
    size_t *ends;
    int count;
} NormalizedText;

typedef struct {
    long matches;
    double milliseconds;
} SearchStats;

static void die(const char *message) {
    fprintf(stderr, "Error: %s\n", message);
    exit(EXIT_FAILURE);
}

static char *duplicate_range(const char *text, size_t start, size_t end) {
    size_t length = end - start;
    char *copy = malloc(length + 1);
    if (!copy) {
        die("out of memory");
    }
    memcpy(copy, text + start, length);
    copy[length] = '\0';
    return copy;
}

static char *read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "Error: cannot open '%s': %s\n", path, strerror(errno));
        exit(EXIT_FAILURE);
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        die("could not seek input file");
    }
    long size = ftell(file);
    if (size < 0) {
        die("could not measure input file");
    }
    rewind(file);

    char *buffer = malloc((size_t)size + 1);
    if (!buffer) {
        die("out of memory");
    }

    size_t read = fread(buffer, 1, (size_t)size, file);
    if (read != (size_t)size && ferror(file)) {
        die("could not read input file");
    }
    buffer[read] = '\0';
    fclose(file);
    return buffer;
}

static void push_word(NormalizedText *doc, size_t start, size_t end) {
    size_t next = (size_t)doc->count + 1;
    size_t *starts = realloc(doc->starts, next * sizeof(*doc->starts));
    size_t *ends = realloc(doc->ends, next * sizeof(*doc->ends));
    if (!starts || !ends) {
        free(starts);
        free(ends);
        die("out of memory");
    }
    doc->starts = starts;
    doc->ends = ends;
    doc->starts[doc->count] = start;
    doc->ends[doc->count] = end;
    doc->count++;
}

static NormalizedText normalize_text(const char *raw) {
    size_t length = strlen(raw);
    char *clean = malloc(length + 1);
    if (!clean) {
        die("out of memory");
    }

    NormalizedText doc = {clean, NULL, NULL, 0};
    bool in_word = false;
    size_t write_index = 0;
    size_t word_start = 0;

    for (size_t i = 0; i < length; i++) {
        unsigned char ch = (unsigned char)raw[i];
        if (isalnum(ch)) {
            if (!in_word) {
                if (write_index > 0 && clean[write_index - 1] != ' ') {
                    clean[write_index++] = ' ';
                }
                word_start = write_index;
                in_word = true;
            }
            clean[write_index++] = (char)tolower(ch);
        } else if (in_word) {
            push_word(&doc, word_start, write_index);
            clean[write_index++] = ' ';
            in_word = false;
        }
    }

    if (in_word) {
        push_word(&doc, word_start, write_index);
    }
    while (write_index > 0 && clean[write_index - 1] == ' ') {
        write_index--;
    }
    clean[write_index] = '\0';
    return doc;
}

static void free_normalized(NormalizedText *doc) {
    free(doc->text);
    free(doc->starts);
    free(doc->ends);
    doc->text = NULL;
    doc->starts = NULL;
    doc->ends = NULL;
    doc->count = 0;
}

static void compute_lps(const char *pattern, int m, int *lps) {
    int len = 0;
    int i = 1;
    lps[0] = 0;

    while (i < m) {
        if (pattern[i] == pattern[len]) {
            lps[i++] = ++len;
        } else if (len != 0) {
            len = lps[len - 1];
        } else {
            lps[i++] = 0;
        }
    }
}

static int kmp_search(const char *text, const char *pattern) {
    int n = (int)strlen(text);
    int m = (int)strlen(pattern);
    if (m == 0 || n < m) {
        return 0;
    }

    int *lps = malloc((size_t)m * sizeof(*lps));
    if (!lps) {
        die("out of memory");
    }
    compute_lps(pattern, m, lps);

    int i = 0;
    int j = 0;
    int count = 0;
    while (i < n) {
        if (text[i] == pattern[j]) {
            i++;
            j++;
        }

        if (j == m) {
            count++;
            j = lps[j - 1];
        } else if (i < n && text[i] != pattern[j]) {
            if (j != 0) {
                j = lps[j - 1];
            } else {
                i++;
            }
        }
    }

    free(lps);
    return count;
}

static void build_bad_char_table(const char *pattern, int m, int table[UCHAR_MAX + 1]) {
    for (int i = 0; i <= UCHAR_MAX; i++) {
        table[i] = -1;
    }
    for (int i = 0; i < m; i++) {
        table[(unsigned char)pattern[i]] = i;
    }
}

static int boyer_moore_search(const char *text, const char *pattern) {
    int n = (int)strlen(text);
    int m = (int)strlen(pattern);
    if (m == 0 || n < m) {
        return 0;
    }

    int bad_char[UCHAR_MAX + 1];
    build_bad_char_table(pattern, m, bad_char);

    int shift = 0;
    int count = 0;
    while (shift <= n - m) {
        int j = m - 1;
        while (j >= 0 && pattern[j] == text[shift + j]) {
            j--;
        }

        if (j < 0) {
            count++;
            shift++;
        } else {
            int jump = j - bad_char[(unsigned char)text[shift + j]];
            shift += jump > 1 ? jump : 1;
        }
    }
    return count;
}

static double elapsed_ms(clock_t start, clock_t end) {
    return ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
}

static SearchStats scan_source(const NormalizedText *student,
                               const char *source_text,
                               int ngram_size,
                               int (*search)(const char *, const char *)) {
    SearchStats stats = {0, 0.0};
    int total_ngrams = student->count - ngram_size + 1;
    if (total_ngrams <= 0) {
        return stats;
    }

    clock_t start = clock();
    for (int i = 0; i < total_ngrams; i++) {
        size_t from = student->starts[i];
        size_t to = student->ends[i + ngram_size - 1];
        char *pattern = duplicate_range(student->text, from, to);
        if (search(source_text, pattern) > 0) {
            stats.matches++;
        }
        free(pattern);
    }
    clock_t end = clock();
    stats.milliseconds = elapsed_ms(start, end);
    return stats;
}

static void print_usage(const char *program) {
    printf("Usage: %s [-n words] student.txt source1.txt [source2.txt ...]\n", program);
    printf("Example: %s -n 5 samples/student_submission.txt samples/source_article.txt\n", program);
}

static int parse_ngram_size(const char *value) {
    char *end = NULL;
    long parsed = strtol(value, &end, 10);
    if (*value == '\0' || *end != '\0' || parsed < 2 || parsed > 20) {
        die("n-gram size must be an integer from 2 to 20");
    }
    return (int)parsed;
}

int main(int argc, char **argv) {
    int ngram_size = 5;
    int first_path = 1;

    if (argc == 1) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (argc > 2 && strcmp(argv[1], "-n") == 0) {
        ngram_size = parse_ngram_size(argv[2]);
        first_path = 3;
    } else if (argc > 1 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        print_usage(argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc - first_path < 2) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    char *student_raw = read_file(argv[first_path]);
    NormalizedText student = normalize_text(student_raw);
    free(student_raw);

    int total_ngrams = student.count - ngram_size + 1;
    if (total_ngrams <= 0) {
        free_normalized(&student);
        die("student file does not contain enough words for the selected n-gram size");
    }

    printf("=== Plagiarism Checker: KMP vs Boyer-Moore ===\n");
    printf("Student file : %s\n", argv[first_path]);
    printf("Words        : %d\n", student.count);
    printf("N-gram size  : %d\n", ngram_size);
    printf("Total n-grams: %d\n\n", total_ngrams);

    long kmp_total = 0;
    long bm_total = 0;
    double kmp_time = 0.0;
    double bm_time = 0.0;

    printf("%-28s %10s %10s %10s %12s %12s\n",
           "Source", "KMP %", "BM %", "Matches", "KMP ms", "BM ms");
    printf("--------------------------------------------------------------------------------\n");

    for (int i = first_path + 1; i < argc; i++) {
        char *source_raw = read_file(argv[i]);
        NormalizedText source = normalize_text(source_raw);
        free(source_raw);

        SearchStats kmp = scan_source(&student, source.text, ngram_size, kmp_search);
        SearchStats bm = scan_source(&student, source.text, ngram_size, boyer_moore_search);

        double kmp_percent = ((double)kmp.matches * 100.0) / (double)total_ngrams;
        double bm_percent = ((double)bm.matches * 100.0) / (double)total_ngrams;
        printf("%-28s %9.2f%% %9.2f%% %10ld %12.3f %12.3f\n",
               argv[i], kmp_percent, bm_percent, kmp.matches, kmp.milliseconds, bm.milliseconds);

        kmp_total += kmp.matches;
        bm_total += bm.matches;
        kmp_time += kmp.milliseconds;
        bm_time += bm.milliseconds;
        free_normalized(&source);
    }

    int source_count = argc - first_path - 1;
    double kmp_average = ((double)kmp_total * 100.0) / ((double)total_ngrams * source_count);
    double bm_average = ((double)bm_total * 100.0) / ((double)total_ngrams * source_count);

    printf("--------------------------------------------------------------------------------\n");
    printf("Average similarity: KMP %.2f%% | Boyer-Moore %.2f%%\n", kmp_average, bm_average);
    printf("Total runtime     : KMP %.3f ms | Boyer-Moore %.3f ms\n", kmp_time, bm_time);

    free_normalized(&student);
    return EXIT_SUCCESS;
}
