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
#include <stdbool>
#include <stdio>
#include <aparse/aparse.h>

int main(int argc, char **argv)
{
    bool verbose = false;

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG("-q", "--verbose", &verbose,
                       "enable verbose output")
    };

    aparse_result_t result = {0};
    aparse_error_t status = aparse_parse_from_argv(
        argc, argv, args, sizeof(args) / sizeof(args[0]),
        &aparse_default_config, &result);

    if(status == APARSE_ERR_USER && result.user_error == APARSE_UERR_HELP)
    {
        aparse_print_usage(&result);
        aparse_print_help(&result);
    }
    else if(status == APARSE_ERR_USER)
    {
        aparse_print_error(&result);
    }
    else if(status != APARSE_ERR_OK)
    {
        fprintf(stderr, "aparse: %s\n", aparse_strerror(status));
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return status == APARSE_ERR_OK ? 0 : 1;
}
```

`argv[0]` được xem là tên chương trình. Quá trình phân tích bắt đầu từ `argv[1]`.

Cấu hình parser mặc định cung cấp:

- Bộ cấp phát: `malloc`, `realloc` và `free`
- Help: `-h` và `--help`
- Version: `-v` và `--version`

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

`APARSE_EZ_STRING` mong đợi `char **`; đích trỏ tới chuỗi dòng lệnh được tham chiếu trực tiếp. Với bộ đệm `char[]` cố định, dùng `APARSE_EZ_OPTION` hoặc `APARSE_EZ_POSITIONAL` và truyền `sizeof(buffer)`.

`APARSE_EZ_SUBPARSERS` và `APARSE_EZ_SUBPARSER` yêu cầu mảng thực, không phải phần tử đầu tiên của con trỏ bị decayed, vì macro tính `sizeof(array) / sizeof(array[0])`.

## Chuyển đổi giá trị

`aparse_argument_t.type` chọn cách chuyển đổi:

- `APARSE_TYPE_STRING`: `char[]` cố định hoặc `char *` được tham chiếu trực tiếp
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

### `aparse_parse_from_cmdline`

Hàm này được khai báo nhưng chưa triển khai. Luôn trả `APARSE_ERR_UNIMPLEMENTED`.

## Xử lý kết quả và trạng thái

`aparse_error_t` mô tả kết quả thư viện/API. `aparse_user_error_t` mô tả điều kiện dòng lệnh lưu trong `result.user_error`.

```c
aparse_error_t status = aparse_parse_from_argv(...);

if(status == APARSE_ERR_OK)
{
    /* result.user_error là APARSE_UERR_OK */
}
else if(status == APARSE_ERR_USER)
{
    if(result.user_error == APARSE_UERR_HELP)
        aparse_print_help(&result);
    else
        aparse_print_error(&result);
}
else
{
    fprintf(stderr, "%s\n", aparse_strerror(status));
}
```

Yêu cầu help và version trả `APARSE_ERR_USER`, không trả `APARSE_ERR_OK` hay trạng thái riêng:

- `APARSE_UERR_HELP`
- `APARSE_UERR_VERSION`

Đầu vào không hợp lệ dùng:

- `APARSE_UERR_MISSING_VALUE`
- `APARSE_UERR_INVALID_VALUE`
- `APARSE_UERR_VALUE_OVERFLOW`
- `APARSE_UERR_VALUE_UNDERFLOW`
- `APARSE_UERR_VERIFICATION`
- `APARSE_UERR_UNEXPECTED_ARGUMENT`
- `APARSE_UERR_MISSING_POSITIONAL`
- `APARSE_UERR_UNKNOWN_COMMAND`

Dùng `aparse_strerror(status)` và `aparse_user_strerror(result.user_error)` để lấy mô tả dạng chuỗi.

## Các trường kết quả

- `user_error`: điều kiện người dùng được phát hiện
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
- `aparse_print_error(const aparse_result_t *)`: in chẩn đoán cho `result.user_error`
- `aparse_print_help(const aparse_result_t *)`: in positional và option trong scope đã chọn

Mặc định, chẩn đoán dùng `stderr`. Định nghĩa `APARSE_PRINT_TO_STDOUT` trước khi biên dịch để chuyển sang `stdout`. ANSI escapes mặc định được bật và có thể tắt bằng `APARSE_NO_ANSI_ESCAPE`.

## Dọn dẹp

```c
aparse_destroy_result(&result, &aparse_default_config);
```

Truyền cùng cấu hình cấp phát đã dùng để phân tích result. `NULL` sẽ chọn `aparse_default_config` và chỉ hợp lệ với result dùng bộ cấp phát mặc định. `aparse_destroy_result()` giải phóng node subcommand đã chọn, mảng con, chuỗi chẩn đoán và bộ nhớ thuộc parser, sau đó xóa result.

Gọi `aparse_destroy_array(array, config)` cho `aparse_array_t` do parser hoặc bộ cấp phát tùy chỉnh tương thích cấp phát. Hàm này giải phóng `array->data` và xóa array. Không giải phóng bộ nhớ mảng riêng nếu nó đã được `aparse_destroy_result()` giải phóng đệ quy.

Định nghĩa tham số và chuỗi đầu vào không thuộc quyền sở hữu của result nên không được giải phóng.

## Ví dụ

Xem [`example/example.c`](./example/example.c) để có triển khai đầy đủ với nested command, flag, count action, append action, positional, subcommand, extension, default và callback xác thực.
