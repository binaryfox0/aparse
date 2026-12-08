# aparse

[English](README.md) · [Tiếng Việt](README.vi.md)

**aparse** là thư viện C11 nhỏ gọn, không phụ thuộc bên ngoài để phân tích cú pháp tham số dòng lệnh.

Thư viện hỗ trợ các mẫu CLI phổ biến như flag, tùy chọn, tham số vị trí, giá trị lặp lại, subcommand, giá trị mặc định, xác thực dữ liệu, trợ giúp tự động và bộ cấp phát bộ nhớ tùy chỉnh. API được giữ nhỏ gọn và không cần thư viện runtime ngoài C standard library.

## Tính năng

- Tên tùy chọn ngắn và dài, cùng tiền tố do người dùng tự chọn
- Khớp theo chuỗi chính xác và hỗ trợ `--tuy-chon=gia-tri` / `--tuy-chon gia-tri`
- Boolean flag và flag đếm dạng số nguyên có dấu hoặc không dấu
- Tham số vị trí bắt buộc hoặc tùy chọn
- Tùy chọn lặp lại và đích dạng `aparse_array_t`
- Chính xác, tối thiểu, tối đa hoặc nhiều giá trị kết thúc bằng từ phân cách
- Chuỗi, số nguyên có dấu, số nguyên không dấu, float, double và boolean
- Số thập phân và số có tiền tố: `0x`, `0b`, `0o`
- Chuỗi cố định hoặc chuỗi tham chiếu trực tiếp
- Giá trị mặc định
- Hàm callback xác thực giá trị tùy chỉnh
- Subcommand lồng nhau và mở rộng danh sách tham số
- Tự tạo phần usage và help
- Tùy chỉnh dấu hiệu kích hoạt help và version
- Bộ cấp phát bộ nhớ tùy chỉnh và dữ liệu userdata
- Phân tích dòng lệnh Windows và Unix `argv`
- Có thể tắt mã ANSI khi biên dịch
- Thư viện tĩnh và header amalgamated

## Yêu cầu

- Trình biên dịch C11
- CMake 3.10 trở lên

## Biên dịch

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Các tùy chọn CMake hữu ích:

```sh
cmake -S . -B build \
  -DAPARSE_BUILD_TESTS=ON \
  -DAPARSE_BUILD_EXAMPLES=ON \
  -DAPARSE_BUILD_WITH_ASAN=ON \
  -DAPARSE_NO_ANSI_ESCAPE=ON
```

## Bắt đầu nhanh

Thêm public header:

```c
#include <stdbool>
#include <aparse/aparse.h>

int main(int argc, char **argv)
{
    bool verbose = false;
    const char *name = NULL;

    const aparse_argument_t args[] = {
        APARSE_EZ_FLAG("-q", "--verbose", &verbose,
                       "enable verbose output"),
        APARSE_EZ_STRING("-n", "--name", &name,
                         "name to use")
    };

    aparse_result_t result = {0};
    aparse_error_t status = aparse_parse_from_argv(
        argc, argv, args,
        sizeof(args) / sizeof(args[0]),
        &aparse_default_config, &result);

    if(status == APARSE_ERR_OK)
    {
        /* Phân tích thành công. */
    }
    else if(status == APARSE_ERR_USER)
    {
        if(result.user_error == APARSE_UERR_HELP)
        {
            aparse_print_usage(&result);
            aparse_print_help(&result);
        }
        else if(result.user_error == APARSE_UERR_VERSION)
        {
            aparse_print_usage(&result);
        }
        else
        {
            aparse_print_error(&result);
        }
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return status == APARSE_ERR_OK ? 0 : 1;
}
```

`argv[0]` là tên chương trình. Phân tích bắt đầu từ `argv[1]`.

## Các loại tham số

Các EZ macro tiện dụng:

| Macro | Mục đích |
|---|---|
| `APARSE_EZ_FLAG` | Gán `bool` thành `true` |
| `APARSE_EZ_FLAG_FALSE` | Gán `bool` thành `false` |
| `APARSE_EZ_COUNT` | Tăng số nguyên có dấu khi flag xuất hiện |
| `APARSE_EZ_COUNT_UINT` | Tăng số nguyên không dấu khi flag xuất hiện |
| `APARSE_EZ_STRING` | Lưu giá trị chuỗi tham chiếu trực tiếp |
| `APARSE_EZ_INT` | Lưu số nguyên có dấu |
| `APARSE_EZ_UINT` | Lưu số nguyên không dấu |
| `APARSE_EZ_FLOAT` | Lưu giá trị `float` |
| `APARSE_EZ_DOUBLE` | Lưu giá trị `double` |
| `APARSE_EZ_POSITIONAL_STRING` | Lưu chuỗi tham vị trí |
| `APARSE_EZ_POSITIONAL_INT` | Lưu số nguyên có dấu từ tham vị trí |
| `APARSE_EZ_POSITIONAL_UINT` | Lưu số nguyên không dấu từ tham vị trí |
| `APARSE_EZ_POSITIONAL_FLOAT` | Lưu `float` từ tham vị trí |
| `APARSE_EZ_POSITIONAL_DOUBLE` | Lưu `double` từ tham vị trí |
| `APARSE_EZ_SUBPARSERS` | Thêm bộ chọn subcommand |
| `APARSE_EZ_SUBPARSER` | Thêm subcommand và các tham số của nó |
| `APARSE_EZ_EXTENSION` | Chèn thêm một mảng tham số vào scope hiện tại |

Hai macro tổng quát:

- `APARSE_EZ_OPTION(...)`
- `APARSE_EZ_POSITIONAL(...)`

Dùng designated initializer để đặt giá trị mặc định, hàm xác thực, terminator hoặc đích dạng mảng.

## Giá trị và đích lưu trữ

Chuỗi có thể được tham chiếu trực tiếp hoặc lưu trong bộ đệm cố định:

- Dùng `APARSE_STRING_UNBOUNDED` (zero) với `const char **` hoặc `char **` để tham chiếu chuỗi đầu vào.
- Dùng `sizeof(buffer)` để sao chép chuỗi vào bộ đệm `char[]` cố định.

Số nguyên dùng bộ nhớ 1, 2, 4 hoặc 8 byte. Float và double dùng kiểu C tương ứng.

Giá trị lặp lại và chính sách nargs khác `NONE` dùng đích `aparse_array_t *`:

```c
aparse_array_t names = {0};

const aparse_argument_t args[] = {
    {
        .kind = APARSE_ARGUMENT_OPTION,
        .type = APARSE_TYPE_STRING,
        .action = APARSE_ACTION_APPEND,
        .longopt = "--name",
        .out_val = &names,
        .help = "repeatable name"
    }
};
```

Dùng `aparse_destroy_array()` hoặc `aparse_destroy_result()` với cùng cấu hình cấp phát để giải phóng bộ nhớ thuộc parser.

## Số lượng giá trị

Dùng `APARSE_NARGS(mode, count)` cho option và positional:

| Chế độ | Hành vi |
|---|---|
| `APARSE_NARGS_NONE` | Một giá trị; flag không nhận giá trị |
| `EXACT, count` | Yêu cầu đúng `count` giá trị |
| `MINIMUM, count` | Yêu cầu ít nhất `count` giá trị liên tiếp |
| `MAXIMUM, count` | Đọc tối đa `count` giá trị |
| `UNTIL, count` | Yêu cầu ít nhất `count` giá trị và dừng ở terminator |

Ví dụ terminator:

```c
{
    .kind = APARSE_ARGUMENT_OPTION,
    .type = APARSE_TYPE_STRING,
    .action = APARSE_ACTION_APPEND,
    .longopt = "--list",
    .out_val = &values,
    .nargs = APARSE_NARGS(APARSE_NARGS_UNTIL, 1),
    .terminator = "--end"
}
```

## Giá trị mặc định và xác thực

Giá trị mặc định được áp dụng cho tham số chưa thay đổi vào cuối scope xử lý thành công. `APARSE_PTR(type, value)` tạo con trỏ compound literal:

```c
{
    .kind = APARSE_ARGUMENT_OPTION,
    .type = APARSE_TYPE_UINT,
    .shortopt = "-j",
    .longopt = "--jobs",
    .out_val = &jobs,
    .size = sizeof(jobs),
    .default_val = APARSE_PTR(uint32_t, 1)
}
```

Callback xác thực có thể từ chối giá trị đã chuyển đổi:

```c
static const char *verify_mode(
    void *userdata,
    const aparse_argument_t *argument,
    const void *value)
{
    (void)userdata;
    (void)argument;

    return *(const int *)value >= 0
        ? NULL
        : "mode must not be negative";
}

/* Gán .verify = { .verify_fn = verify_mode } cho tham số. */
```

Lỗi xác thực trả về `APARSE_UERR_VERIFICATION`; `result.verification_error` chứa thông báo do callback trả về.

## Subcommand

Các tham số có thể được tổ chức thành scope lồng nhau:

```c
static const aparse_argument_t run_args[] = {
    APARSE_EZ_FLAG("-f", "--force", &force,
                   "force the operation")
};

static const aparse_argument_t commands[] = {
    APARSE_EZ_SUBPARSER("run", "run an operation", run_args)
};

static const aparse_argument_t args[] = {
    APARSE_EZ_SUBPARSERS("COMMAND", commands)
};
```

Subcommand đã chọn nằm trong `aparse_result_t.subcommand_root.children`. Mỗi node chứa định nghĩa subcommand đã chọn và các node con được chọn đệ quy.

`APARSE_EZ_EXTENSION(...)` chèn mảng tham số vào scope hiện tại; nó không tạo ranh giới subcommand.

## API phân tích

### Phân tích `argv`

```c
aparse_error_t aparse_parse_from_argv(
    int argc,
    char *const *argv,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

### Phân tích dòng lệnh Windows

```c
aparse_error_t aparse_parse_from_win32_cmdline(
    const char *cmdline,
    size_t cmdline_len,
    const aparse_argument_t *args,
    size_t args_count,
    const aparse_config_t *config,
    aparse_result_t *result);
```

Parser Windows hỗ trợ chuỗi trích dẫn và quy tắc dấu gạch chéo ngược của dòng lệnh Windows.

## Cấu hình

`aparse_default_config` cung cấp:

- `malloc`, `realloc` và `free`
- Help: `-h` và `--help`
- Version: `-v` và `--version`

`aparse_config_t` tùy chỉnh có thể đặt tên help/version, callback cấp phát và userdata riêng. Callback `realloc` và `free` là bắt buộc. Nếu bỏ qua `malloc`, bộ cấp phát sẽ fallback sang `realloc(userdata, NULL, size)`.

Gán `NULL` cho thành viên trigger để tắt tên kích hoạt tương ứng.

## Trạng thái và chẩn đoán

Parser chia trạng thái thành hai tầng:

- `aparse_error_t`: lỗi API, cấp phát, đặc tả hoặc lỗi nội bộ.
- `aparse_user_error_t`: tình trạng đầu vào dòng lệnh và control-flow, lưu trong `result.user_error`.

Một số user outcome:

- `APARSE_UERR_HELP`
- `APARSE_UERR_VERSION`
- `APARSE_UERR_MISSING_VALUE`
- `APARSE_UERR_INVALID_VALUE`
- `APARSE_UERR_VALUE_OVERFLOW`
- `APARSE_UERR_VALUE_UNDERFLOW`
- `APARSE_UERR_VERIFICATION`
- `APARSE_UERR_UNEXPECTED_ARGUMENT`
- `APARSE_UERR_MISSING_POSITIONAL`
- `APARSE_UERR_UNKNOWN_COMMAND`

Lấy mô tả bằng:

```c
aparse_strerror(status);
aparse_user_strerror(result.user_error);
```

Các hàm xuất thông tin:

```c
aparse_print_usage(&result);
aparse_print_error(&result);
aparse_print_help(&result);
```

Mặc định, thông tin được ghi ra stderr. Khi biên dịch với `APARSE_PRINT_TO_STDOUT`, thông tin đi ra stdout. Dùng `APARSE_NO_ANSI_ESCAPE` để tắt mã ANSI.

## Vòng đời và dọn dẹp

Định nghĩa tham số và chuỗi đầu vào được tham chiếu trực tiếp. Chúng phải còn tồn tại trong quá trình phân tích và khi đọc kết quả.

Khởi tạo result bằng `{0}` và hủy sau khi sử dụng:

```c
aparse_result_t result = {0};
/* phân tích */
aparse_destroy_result(&result, &aparse_default_config);
```

Truyền cùng cấu hình cấp phát đã dùng cho `aparse_destroy_result()`.

## Ví dụ

Ví dụ đầy đủ minh họa subcommand lồng nhau, giá trị mặc định, giá trị lặp lại, extension, xác thực và xử lý kết quả nằm trong [`example/example.c`](example/example.c).

Tham chiếu API chi tiết: [`DOCS.vi.md`](DOCS.vi.md).
