#ifndef APARSE_COMPLETION_H
#define APARSE_COMPLETION_H

typedef struct aparse_completion aparse_completion_t;
typedef struct aparse_config aparse_config_t;
void aparse__destroy_completion(
        aparse_completion_t *completion,
        const aparse_config_t *config);


#endif /* APARSE_COMPLETION_H */