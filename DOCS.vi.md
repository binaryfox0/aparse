# Tài liệu aparse

[English](DOCS.md) · [Tiếng Việt](DOCS.vi.md)

Tài liệu sau mô tả public API và hành vi phân tích cú pháp được hỗ trợ của thư viện.

## Biên dịch

Dự án sử dụng CMake:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Thêm public header:

```c
#include <aparse/aparse.h>
```

## Bắt đầu nhanh

```c
#include <stdbool.h>
#include <stdio.h>
#include <aparse/aparse.h>

int main(int argc, char **argv)
{
    bool verbose = false;
    int exit_code = 0;

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG("-q", "--verbose", &verbose,
                       "enable verbose output")
    };

    aparse_result_t result = {0};
    aparse_error_t status = aparse_parse_from_argv(
        argc, argv, args, sizeof(args) / sizeof(args[0]),
        &aparse_default_config, &result);

    if(status == APARSE_ERR_OK)
    {
        /* Phân tích thành công. */
    }
    else if(status == APARSE_ERR_USER)
    {
        if(result.user_error == APARSE_UERR_BUILTIN_ACTION)
        {
            switch(result.builtin_action)
            {
                case APARSE_BUILTIN_ACTION_HELP:
                    aparse_print_usage(&result);
                    aparse_print_help(&result, &aparse_default_config);
                    break;

                case APARSE_BUILTIN_ACTION_VERSION:
                    /* In thông tin phiên bản riêng của ứng dụng. */
                    break;

                case APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT:
                    aparse_print_completion_script(&result);
                    break;

                default:
                    aparse_print_error(&result);
                    exit_code = 1;
                    break;
            }
        }
        else
        {
            aparse_print_error(&result);
            exit_code = 1;
        }
    }
    else
    {
        fprintf(stderr, "aparse: %s\n", aparse_strerror(status));
        exit_code = 1;
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return exit_code;
}
```

`argv[0]` được xem là tên chương trình. Quá trình phân tích bắt đầu từ `argv[1]`.

Cấu hình parser mặc định cung cấp:

- Bộ cấp phát: `malloc`, `realloc` và `free`
- Help: `-h` và `--help`
- Version: `-v` và `--version`
- Script completion: `--completion-script SHELL` (Bash)

Cấu hình tùy chỉnh bắt buộc cung cấp `realloc` và `free`. `malloc` là tùy chọn; khi bỏ qua, việc cấp phát dùng `realloc(userdata, NULL, size)`.

## Các loại tham số

| Loại | Ý nghĩa |
|---|---|
| `APARSE_ARGUMENT_POSITIONAL` | Token chưa khớp tùy chọn, được tiêu thụ theo thứ tự định nghĩa positional |
| `APARSE_ARGUMENT_FLAG` | Tùy chọn không nhận giá trị; hỗ trợ action true, false và count |
| `APARSE_ARGUMENT_OPTION` | Tùy chọn có tên, nhận một hoặc nhiều giá trị |
| `APARSE_ARGUMENT_SUBPARSER` | Một subcommand có tên trong mảng con của subparsers |
| `APARSE_ARGUMENT_SUBPARSERS` | Bộ chọn subcommand dạng positional |
| `APARSE_ARGUMENT_EXTENSION` | Chèn mảng tham số con vào scope hiện tại |

Tên option và flag gồm tiền tố do người gọi chọn. Việc khớp là chính xác, không hỗ trợ viết tắt. Option chấp nhận cả giá trị riêng và cú pháp `--name=value`.

## EZ macros

Các macro này dành cho mảng tham số tĩnh hoặc trên stack:

- `APARSE_EZ_OPTION(type, action, nargs, shortopt, longopt, out, size, help)`
- `APARSE_EZ_POSITIONAL(type, action, nargs, metavar, out, size, help)`
- `APARSE_EZ_STRING(shortopt, longopt, out, help)`
- `APARSE_EZ_INT`, `APARSE_EZ_UINT`, `APARSE_EZ_FLOAT`, `APARSE_EZ_DOUBLE`
- `APARSE_EZ_FLAG`, `APARSE_EZ_FLAG_FALSE`
- `APARSE_EZ_COUNT`, `APARSE_EZ_COUNT_UINT`
- `APARSE_EZ_POSITIONAL_STRING`, `APARSE_EZ_POSITIONAL_INT`, `APARSE_EZ_POSITIONAL_UINT`, `APARSE_EZ_POSITIONAL_FLOAT`, `APARSE_EZ_POSITIONAL_DOUBLE`
- `APARSE_EZ_SUBPARSER(name, help, children_array)`
- `APARSE_EZ_SUBPARSERS(metavar, subparser_array)`
- `APARSE_EZ_EXTENSION(extension_args_array)`

`APARSE_EZ_STRING` mong đợi `char **`; đích trỏ tới token UTF-8 được tham chiếu trực tiếp trong `result.cmdline.tok`. Với bộ đệm `char[]` cố định, dùng `APARSE_EZ_OPTION` hoặc `APARSE_EZ_POSITIONAL` và truyền `sizeof(buffer)`.

`APARSE_EZ_SUBPARSERS` và `APARSE_EZ_SUBPARSER` yêu cầu mảng thực, không phải phần tử đầu tiên của con trỏ bị decayed, vì macro tính `sizeof(array) / sizeof(array[0])`.

## Chuyển đổi giá trị

`aparse_argument_t.type` chọn cách chuyển đổi:

- `APARSE_TYPE_STRING`: `char[]` cố định hoặc `const char *` tham chiếu vào `result.cmdline.tok`
- `APARSE_TYPE_UTF16_STRING`: `uint16_t[]` cố định hoặc `const uint16_t *` được tham chiếu trực tiếp. Với đích có kích thước cố định, `.size` là sức chứa tính theo đơn vị UTF-16, bao gồm ký tự zero kết thúc; với đích tham chiếu trực tiếp, dùng `APARSE_STRING_UNBOUNDED`.
- `APARSE_TYPE_INT`: đích số nguyên có dấu
- `APARSE_TYPE_UINT`: đích số nguyên không dấu
- `APARSE_TYPE_FLOAT`: `float`
- `APARSE_TYPE_DOUBLE`: `double`
- `APARSE_TYPE_BOOL`: `bool`, dùng với action của flag

Số nguyên chấp nhận đầu vào thập phân có hoặc không dấu và tiền tố `0x`, `0b`, `0o`. Đích phải rộng 1, 2, 4 hoặc 8 byte. Float và double có kiểm tra khoảng và underflow. Chuỗi cố định phải đủ chỗ cho ký tự kết thúc NUL; nếu không parser trả `APARSE_UERR_VALUE_OVERFLOW`.

Verifier tùy chỉnh có thể từ chối giá trị đã chuyển đổi:

```c
static const char *verify_mode(
    void *userdata,
    const aparse_argument_t *argument,
    const void *value)
{
    (void)userdata;
    (void)argument;
    return *(const int *)value >= 0 ? NULL : "mode must not be negative";
}
```

Việc xác thực chạy sau khi chuyển đổi. Lỗi được báo là `APARSE_UERR_VERIFICATION` và `verification_error` nhận chuỗi thông báo từ callback.

## Actions

- `APARSE_ACTION_STORE`: thay đích bằng một giá trị đã phân tích
- `APARSE_ACTION_APPEND`: thêm giá trị vào `aparse_array_t`
- `APARSE_ACTION_COUNT`: tăng đích số nguyên hoặc unsigned mỗi khi xuất hiện
- `APARSE_ACTION_STORE_TRUE`: đặt đích bool thành true
- `APARSE_ACTION_STORE_FALSE`: đặt đích bool thành false

Với boolean, `APARSE_EZ_FLAG` lưu true còn `APARSE_EZ_FLAG_FALSE` lưu false. Count action yêu cầu đích số nguyên có dấu hoặc không dấu.

## Số lượng giá trị

Dùng `APARSE_NARGS(mode, count)` trong `nargs`:

| Chế độ | Hành vi |
|---|---|
| `APARSE_NARGS_NONE` | Tiêu thụ đúng một giá trị cho option/positional; flag không tiêu thụ giá trị |
| `APARSE_NARGS(APARSE_NARGS_EXACT, v)` | Yêu cầu đúng `v` giá trị |
| `APARSE_NARGS(APARSE_NARGS_MINIMUM, v)` | Yêu cầu ít nhất `v` giá trị; tiêu thụ các giá trị liên tiếp còn lại |
| `APARSE_NARGS(APARSE_NARGS_MAXIMUM, v)` | Tiêu thụ tối đa `v` giá trị |
| `APARSE_NARGS(APARSE_NARGS_UNTIL, v)` | Yêu cầu ít nhất `v` giá trị và dừng tại `terminator` |

Với `UNTIL`, đặt `terminator` là token kết thúc danh sách. Token kết thúc được tiêu thụ nhưng không được lưu.

Tham số dùng action `APPEND` hoặc bất kỳ chế độ nargs nào khác `NONE` sẽ dùng đích `aparse_array_t *`. `size` là kích thước phần tử đích với APPEND và bộ nhớ mảng MINIMUM/MAXIMUM. Parser cấp phát bộ nhớ mảng, ghi các phần tử và đặt `array.size` khi scope hoàn tất.

## Giá trị mặc định

Gán `default_val` tới con trỏ chứa giá trị mặc định. Giá trị mặc định chỉ được áp dụng cho tham số chưa được chạm khi scope kết thúc.

- Chuỗi cố định được chép tới giới hạn bộ đệm và kết thúc bằng NUL.
- Chuỗi không giới hạn chép giá trị `const char *`.
- Giá trị nguyên thủy được chép bằng `arg->size` byte.
- Positional có mặc định trở thành tùy chọn.
- Subcommand và đích mảng không áp dụng mặc định qua `default_val`.

## Subcommand

Bộ chọn subcommand là mục positional dạng `APARSE_ARGUMENT_SUBPARSERS`. Mỗi con là `APARSE_ARGUMENT_SUBPARSER`, trong đó `longopt` là tên lệnh còn `children` chứa tham số của lệnh:

```c
static const aparse_argument_t run_args[] = {
    APARSE_EZ_FLAG(NULL, "--force", &force, "force the operation")
};

static const aparse_argument_t commands[] = {
    APARSE_EZ_SUBPARSER("run", "run an operation", run_args)
};

static const aparse_argument_t args[] = {
    APARSE_EZ_SUBPARSERS("COMMAND", commands)
};
```

Subcommand đã chọn được lưu trong `aparse_result_t.subcommand_root.children`. Mỗi node chứa định nghĩa lệnh đã chọn và các node con tiếp theo. Độ sâu lồng nhau giới hạn bởi `APARSE_MAX_DEPTH`, hiện tại là 8.

Mục `APARSE_ARGUMENT_EXTENSION` trải `children` vào scope hiện tại. Nó không tạo ranh giới subcommand.

## Hoàn tất lệnh (Shell completion)

Một tham số có thể tạo danh sách giá trị gợi ý động thông qua `completion_fn`.
Callback nhận `userdata`, định nghĩa tham số, tiền tố hiện tại và callback phát candidate:

```c
#include <aparse/aparse.h>

typedef struct
{
    const char *const *values;
    size_t count;
} format_set_t;

static const char *const formats[] = {"json", "yaml"};
static char *format = NULL;
static format_set_t format_set = {
    formats, sizeof(formats) / sizeof(formats[0])
};

static bool complete_formats(
    void *userdata,
    const aparse_argument_t *arg,
    const char *prefix,
    aparse_completion_emit_fn emit,
    void *emit_userdata)
{
    const format_set_t *set = userdata;

    (void)arg;
    (void)prefix;

    for(size_t i = 0; i < set->count; i++)
    {
        if(!emit(emit_userdata, set->values[i]))
            return false;
    }

    return true;
}

static const aparse_argument_t args[] = {
    {
        .kind = APARSE_ARGUMENT_OPTION,
        .type = APARSE_TYPE_STRING,
        .longopt = "--format",
        .out_val = &format,
        .size = APARSE_STRING_UNBOUNDED,
        .verify = { .userdata = &format_set },
        .completion_fn = complete_formats
    }
};
```

Callback phát các chuỗi candidate hoàn chỉnh; aparse lọc chúng theo tiền tố
hiện tại và ghi các candidate được phân tách bằng NUL vào `stdout`. Trả về
`false` nếu quá trình tạo candidate thất bại. Callback nhận `userdata`, 
nhờ đó có thể dùng chung một ngữ cảnh ứng dụng cho xác thực và completion. 
Với cú pháp `--option=value`, callback chỉ nhận phần giá trị làm tiền tố; 
emitter sẽ khôi phục cách viết option trong candidate.

Để tạo candidate cho shell, hãy phân tích các từ hoàn chỉnh đứng trước từ đang
được hoàn tất, sau đó gọi `aparse_print_completion(&result, prefix, config)`.
Trường `stack` của result lưu chuỗi scope lệnh đã chọn từ gốc đến sâu nhất, kể
cả khi quá trình phân tích kết thúc bằng lỗi thiếu positional hoặc giá trị của
option. Completion tìm các option và subcommand từ những định nghĩa này, đồng
thời đệ quy trải phẳng các mục `APARSE_ARGUMENT_EXTENSION`.

Action tích hợp `--completion-script SHELL` hiện hỗ trợ `bash`.
`aparse_print_completion_script()` in hàm đăng ký completion đã tạo ra; ứng
dụng có thể cung cấp tính năng này qua `--completion-script=bash` để người dùng
evaluate nội dung đầu ra:

```bash
eval "$(myapp --completion-script=bash)"
```

Phần tích hợp Bash gọi ứng dụng với `__complete bash ...` và sử dụng đầu ra
candidate phân tách bằng NUL. Ứng dụng cần chỉ phân tích các từ đứng trước
`COMP_CWORD`, sau đó truyền từ hiện tại làm `prefix` cho
`aparse_print_completion()`.

## API phân tích

### `aparse_parse_from_argv`

```c
aparse_error_t aparse_parse_from_argv(
    int argc,
    char *const *argv,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

Triển khai yêu cầu:

- `argc > 0`
- `argv` khác NULL
- `config` hợp lệ với callback `realloc` và `free`
- `result` khác NULL
- `args != NULL` nếu `args_count > 0`

Parser từ chối giá trị thiếu, positional bắt buộc thiếu, lệnh không tồn tại, root argument ngoài ý muốn, giá trị không hợp lệ/vượt phạm vi, xác thực thất bại và đặc tả không hợp lệ. Chuỗi đầu vào và định nghĩa tham số được tham chiếu trực tiếp; chúng phải tồn tại khi kết quả được đọc.

Kết quả được xóa ở đầu quá trình phân tích. Khởi tạo bằng `{0}` và giải phóng bộ nhớ thuộc parser sau khi hoàn tất.

### `aparse_parse_from_win32_cmdline`

```c
aparse_error_t aparse_parse_from_win32_cmdline(
    const char *cmdline,
    size_t cmdline_len,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

Hàm này phân tích chuỗi dòng lệnh theo quy tắc Windows trên mọi nền tảng build
được hỗ trợ. `cmdline_len` được tính bằng byte; chuỗi đầu vào không bắt buộc
phải kết thúc bằng NUL. Các chuỗi tham số sau khi phân tích được lưu trong bộ
nhớ thuộc quyền sở hữu của result và còn hợp lệ cho đến khi gọi
`aparse_destroy_result()`. Dữ liệu token hóa tương tự được cung cấp qua
`result.cmdline` với mọi hàm phân tích:

- `cmdline.tok` là mảng `char **` chứa các token UTF-8 kết thúc bằng NUL.
- `cmdline.utf16_toks` là mảng `uint16_t **` chứa các token UTF-16 tương ứng, cũng kết thúc bằng NUL.
- `cmdline.tok_count` là số token, bao gồm cả tên chương trình.

Token đầu vào phải là UTF-8 hợp lệ. Với mỗi encoding, mảng con trỏ và vùng dữ
liệu token liên tục tương ứng dùng chung một lần cấp phát. Không tự giải phóng
hoặc sửa đổi các bộ đệm này; `aparse_destroy_result()` sẽ giải phóng cả hai dạng.
Giá trị `APARSE_TYPE_UTF16_STRING` tham chiếu trực tiếp
sẽ trỏ vào token UTF-16 tương ứng, kể cả khi giá trị nằm sau dấu phân cách trong
một tùy chọn nội tuyến. Giá trị UTF-16 có kích thước cố định được chuyển đổi vào
bộ đệm của người gọi và luôn có ký tự zero kết thúc.

## Xử lý kết quả và trạng thái

`aparse_error_t` mô tả kết quả của thư viện/API. `aparse_user_error_t` mô tả
điều kiện dòng lệnh được lưu trong `result.user_error`.

```c
aparse_error_t status = aparse_parse_from_argv(...);

if(status == APARSE_ERR_OK)
{
    /* Phân tích thành công. */
}
else if(status == APARSE_ERR_USER)
{
    if(result.user_error == APARSE_UERR_BUILTIN_ACTION)
    {
        switch(result.builtin_action)
        {
            case APARSE_BUILTIN_ACTION_HELP:
                aparse_print_usage(&result);
                aparse_print_help(&result, &aparse_default_config);
                break;

            case APARSE_BUILTIN_ACTION_VERSION:
                /* In thông tin phiên bản riêng của ứng dụng. */
                break;

            case APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT:
                aparse_print_completion_script(&result);
                break;

            default:
                aparse_print_error(&result);
                break;
        }
    }
    else
    {
        aparse_print_error(&result);
    }
}
else
{
    fprintf(stderr, "%s\n", aparse_strerror(status));
}
```

Các trigger help, version và completion-script được cấu hình sẽ trả về
`APARSE_ERR_USER` với `result.user_error == APARSE_UERR_BUILTIN_ACTION`. Kiểm tra
`result.builtin_action` để xác định action được yêu cầu:

- `APARSE_BUILTIN_ACTION_HELP`
- `APARSE_BUILTIN_ACTION_VERSION`
- `APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT`

Đầu vào không hợp lệ sử dụng các mã sau:

- `APARSE_UERR_MISSING_VALUE`
- `APARSE_UERR_INVALID_VALUE`
- `APARSE_UERR_VALUE_OVERFLOW`
- `APARSE_UERR_VALUE_UNDERFLOW`
- `APARSE_UERR_VERIFICATION`
- `APARSE_UERR_UNEXPECTED_ARGUMENT`
- `APARSE_UERR_MISSING_POSITIONAL`
- `APARSE_UERR_UNKNOWN_COMMAND`

Dùng `aparse_strerror(status)` và `aparse_user_strerror(result.user_error)` để
lấy mô tả trạng thái dạng chuỗi.

## Các trường kết quả

- `user_error`: điều kiện người dùng được phát hiện
- `builtin_action`: built-in action đã khớp khi `user_error` là `APARSE_UERR_BUILTIN_ACTION`
- `completion_kind`: shell được chọn trong yêu cầu tạo completion script
- `verification_error`: văn bản từ verifier khi xác thực thất bại
- `expected_count`: số giá trị mong đợi cho chẩn đoán giá trị thiếu
- `arg` và `arg_count`: ngữ cảnh định nghĩa tham số liên quan đến kết quả
- `stack` và `stack_frame_count`: scope gốc và scope lồng nhau
- `strings`: chuỗi chẩn đoán cấp phát động
- `value`: giá trị đầu vào liên quan đến lỗi, nếu có
- `subcommand_root`: cây subcommand đã chọn

Với `APARSE_UERR_MISSING_POSITIONAL` và `APARSE_UERR_UNEXPECTED_ARGUMENT`, `strings` chứa tên hoặc token ngoài ý muốn. Với `APARSE_UERR_UNKNOWN_COMMAND`, `arg` là mục subparsers và `value` là lệnh không tồn tại.

## Đầu ra

Các hàm xuất thông tin:

- `aparse_get_program_name(char *buffer, size_t size)`: ghi basename của executable trên Linux/Windows, hoặc `"unknown"` nếu không lấy được
- `aparse_print_usage(const aparse_result_t *)`: in usage của scope đã chọn
- `aparse_print_error(const aparse_result_t *)`: in chẩn đoán tương ứng với `result.user_error`
- `aparse_print_help(const aparse_result_t *, const aparse_config_t *)`: in các positional và option trong scope đã chọn
- `aparse_print_completion_script(const aparse_result_t *)`: in script tích hợp shell được chọn trong yêu cầu tạo completion script
- `aparse_print_completion(const aparse_result_t *, const char *, const aparse_config_t *)`: in các candidate completion được phân tách bằng NUL ra `stdout`

Mặc định, các chẩn đoán được ghi ra `stderr`. Định nghĩa
`APARSE_PRINT_TO_STDOUT` trước khi biên dịch để chuyển đầu ra usage/help/error
sang `stdout`. Completion script và candidate phân tách bằng NUL luôn được ghi
ra `stdout`. ANSI escape được bật mặc định và có thể tắt bằng cách định nghĩa
`APARSE_NO_ANSI_ESCAPE`.

## Dọn dẹp

```c
aparse_destroy_result(&result, &aparse_default_config);
```

Truyền cùng cấu hình cấp phát đã dùng để phân tích result. `NULL` sẽ chọn `aparse_default_config` và chỉ hợp lệ với result dùng bộ cấp phát mặc định. `aparse_destroy_result()` giải phóng node subcommand đã chọn, mảng con, chuỗi chẩn đoán và bộ nhớ thuộc parser, bao gồm cả hai dạng token dòng lệnh, sau đó xóa result.

Gọi `aparse_destroy_array(array, config)` cho `aparse_array_t` do parser hoặc bộ cấp phát tùy chỉnh tương thích cấp phát. Hàm này giải phóng `array->data` và xóa array. Không giải phóng bộ nhớ mảng riêng nếu nó đã được `aparse_destroy_result()` giải phóng đệ quy.

Định nghĩa tham số vẫn được tham chiếu trực tiếp. Các token đầu vào được sao chép vào `result.cmdline` và được giải phóng cùng result.

## Ví dụ

Xem [`example/example.c`](./example/example.c) để có triển khai đầy đủ với nested command, flag, count action, append action, positional, subcommand, extension, default và callback xác thực.
