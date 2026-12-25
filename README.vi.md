# aparse

[English](README.md) · [Tiếng Việt](README.vi.md)

**aparse** là thư viện C11 nhỏ gọn, không phụ thuộc bên ngoài để phân tích tham số dòng lệnh.

Thư viện hỗ trợ các mẫu CLI phổ biến như flag, tùy chọn, tham số vị trí, giá trị lặp lại, subcommand, giá trị mặc định, xác thực dữ liệu, tạo help và bộ cấp phát bộ nhớ tùy chỉnh. API được giữ nhỏ gọn và không cần thư viện runtime ngoài C standard library.

## Tính năng

- Tên tùy chọn ngắn và dài, cùng tiền tố tùy chọn do người dùng định nghĩa
- Khớp chính xác và hỗ trợ cả hai dạng `--tuy-chon=gia-tri` / `--tuy-chon gia-tri`
- Boolean flag và flag đếm dạng số nguyên có dấu hoặc không dấu
- Tham số vị trí bắt buộc hoặc tùy chọn
- Tùy chọn lặp lại và đích lưu trữ dạng `aparse_array_t`
- Số lượng giá trị chính xác, tối thiểu, tối đa hoặc kết thúc bằng token phân cách
- Số nguyên có dấu, số nguyên không dấu, float, double, chuỗi và boolean
- Số nguyên thập phân và số nguyên có tiền tố: `0x`, `0b`, `0o`
- Đích chuỗi có kích thước cố định hoặc tham chiếu trực tiếp
- Giá trị mặc định
- Callback xác thực giá trị tùy chỉnh
- Callback tạo gợi ý hoàn tất giá trị tùy chỉnh
- Subcommand lồng nhau và mở rộng danh sách tham số có thể tái sử dụng
- Tự tạo usage và help
- Tùy chỉnh trigger cho help và version
- Tạo script tích hợp Bash và sinh gợi ý hoàn tất tại runtime
- Bộ cấp phát bộ nhớ tùy chỉnh và userdata của allocator
- Phân tích dòng lệnh Windows bên cạnh Unix `argv`
- Có thể tắt mã ANSI khi biên dịch
- Hỗ trợ build thư viện tĩnh và tạo header amalgamated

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

Để build thư viện bằng CMake:

```sh
cmake --build build
```

## Bắt đầu nhanh

Thêm public header:

```c
#include <stdbool.h>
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
        if(result.user_error == APARSE_UERR_BUILTIN_ACTION &&
           result.builtin_action == APARSE_BUILTIN_ACTION_HELP)
        {
            aparse_print_usage(&result);
            aparse_print_help(&result, &aparse_default_config);
        }
        else if(result.user_error == APARSE_UERR_BUILTIN_ACTION &&
                result.builtin_action == APARSE_BUILTIN_ACTION_VERSION)
        {
            aparse_print_usage(&result);
        }
        else if(result.user_error == APARSE_UERR_BUILTIN_ACTION &&
                result.builtin_action == APARSE_BUILTIN_ACTION_COMPLETION_SCRIPT)
        {
            aparse_print_completion_script(&result);
        }
        else
        {
            aparse_print_error(&result);
        }
    }
    else
    {
        /* Lỗi API, đặc tả, cấp phát hoặc lỗi nội bộ. */
    }

    aparse_destroy_result(&result, &aparse_default_config);
    return status == APARSE_ERR_OK ? 0 : 1;
}
```

`argv[0]` là tên chương trình. Việc phân tích bắt đầu từ `argv[1]`.

## Các loại tham số

Các EZ macro cung cấp cách khai báo tiện dụng cho những trường hợp phổ biến:

| Macro | Mục đích |
|---|---|
| `APARSE_EZ_FLAG` | Gán `bool` thành `true` |
| `APARSE_EZ_FLAG_FALSE` | Gán `bool` thành `false` |
| `APARSE_EZ_COUNT` | Tăng số nguyên có dấu mỗi khi flag xuất hiện |
| `APARSE_EZ_COUNT_UINT` | Tăng số nguyên không dấu mỗi khi flag xuất hiện |
| `APARSE_EZ_STRING` | Lưu giá trị tùy chọn dưới dạng `const char *` tham chiếu trực tiếp |
| `APARSE_EZ_INT` | Lưu giá trị số nguyên có dấu |
| `APARSE_EZ_UINT` | Lưu giá trị số nguyên không dấu |
| `APARSE_EZ_FLOAT` | Lưu giá trị `float` |
| `APARSE_EZ_DOUBLE` | Lưu giá trị `double` |
| `APARSE_EZ_POSITIONAL_STRING` | Lưu chuỗi tham số vị trí được tham chiếu trực tiếp |
| `APARSE_EZ_POSITIONAL_INT` | Lưu số nguyên có dấu từ tham số vị trí |
| `APARSE_EZ_POSITIONAL_UINT` | Lưu số nguyên không dấu từ tham số vị trí |
| `APARSE_EZ_POSITIONAL_FLOAT` | Lưu `float` từ tham số vị trí |
| `APARSE_EZ_POSITIONAL_DOUBLE` | Lưu `double` từ tham số vị trí |
| `APARSE_EZ_SUBPARSERS` | Thêm bộ chọn subcommand |
| `APARSE_EZ_SUBPARSER` | Thêm một subcommand cùng các tham số của nó |
| `APARSE_EZ_EXTENSION` | Chèn một mảng tham số khác vào scope hiện tại |

Các macro tổng quát cho phép truy cập mọi trường công khai của argument:

- `APARSE_EZ_OPTION(...)`
- `APARSE_EZ_POSITIONAL(...)`

Dùng designated initializer để thiết lập giá trị mặc định, callback xác thực, terminator và đích lưu trữ dạng mảng.

## Giá trị và đích lưu trữ

Đích chuỗi có thể là chuỗi tham chiếu trực tiếp hoặc bộ đệm có kích thước cố định:

- Dùng `APARSE_STRING_UNBOUNDED` (giá trị zero) cùng vùng lưu trữ `const char **` hoặc `char **` để tham chiếu token UTF-8 đã phân tích trong `result.cmdline.tok`.
- Dùng `sizeof(buffer)` để sao chép chuỗi vào bộ đệm `char[]` có kích thước cố định.
- Dùng `APARSE_TYPE_UTF16_STRING` với `const uint16_t **` để tham chiếu trực tiếp chuỗi UTF-16, hoặc dùng bộ đệm `uint16_t[]` và đặt `.size` bằng sức chứa tính theo đơn vị UTF-16 (bao gồm cả ký tự kết thúc).

Mỗi kết quả phân tích đều chứa `result.cmdline`, cung cấp hai dạng token:
`cmdline.tok` (`char **`) và `cmdline.utf16_toks` (`uint16_t **`). Mỗi phần tử
là một token kết thúc bằng NUL và `tok_count` bao gồm tên chương trình. Cả hai
dạng đều thuộc quyền sở hữu của result và còn hợp lệ cho đến khi gọi
`aparse_destroy_result()`. Token đầu vào phải là UTF-8 hợp lệ.

Đích số nguyên sử dụng vùng lưu trữ 1, 2, 4 hoặc 8 byte. Float và double sử dụng kích thước của kiểu C tương ứng.

Giá trị lặp lại và giá trị có chính sách nargs khác `NONE` cần đích `aparse_array_t *`:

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

Giải phóng vùng nhớ của mảng do parser quản lý bằng `aparse_destroy_array()` hoặc `aparse_destroy_result()` với cùng cấu hình allocator đã dùng khi phân tích.

## Số lượng giá trị

Dùng `APARSE_NARGS(mode, count)` cho option và positional:

| Chế độ | Hành vi |
|---|---|
| `APARSE_NARGS_NONE` | Một giá trị; flag không nhận giá trị |
| `EXACT, count` | Yêu cầu chính xác `count` giá trị |
| `MINIMUM, count` | Yêu cầu ít nhất `count` giá trị và đọc các giá trị liên tiếp |
| `MAXIMUM, count` | Đọc tối đa `count` giá trị |
| `UNTIL, count` | Yêu cầu ít nhất `count` giá trị và dừng tại terminator |

Chính sách `UNTIL` tổng quát sẽ đọc token terminator nhưng không lưu token đó:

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

Giá trị mặc định được áp dụng cho các argument chưa được thay đổi ở cuối quá trình phân tích scope thành công. `APARSE_PTR(type, value)` tạo compound-literal pointer, phù hợp với mảng argument có thời gian sống static hoặc trên stack:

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

Callback xác thực có thể từ chối một giá trị sau khi chuyển đổi:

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

/* Gán .verify = { .verify_fn = verify_mode } cho argument. */
```

Lỗi xác thực được báo qua `APARSE_UERR_VERIFICATION`; `result.verification_error` nhận chuỗi chẩn đoán do callback trả về.

## Subcommand

Các argument có thể được tổ chức thành những scope lệnh lồng nhau:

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

Subcommand đã chọn có thể được truy cập trong `aparse_result_t.subcommand_root.children`. Mỗi node chứa định nghĩa argument tương ứng với subcommand đã chọn và các node con được chọn đệ quy.

`APARSE_EZ_EXTENSION(...)` chèn một mảng argument vào scope bao quanh; extension không tạo ranh giới subcommand.

## Hoàn tất lệnh trong shell

Một argument có thể cung cấp các giá trị gợi ý động thông qua `completion_fn`. Callback nhận cùng `verify`, cùng argument, tiền tố hiện tại và một emitter để xuất các chuỗi gợi ý:

```c
typedef struct {
    const char *const *values;
    size_t count;
} format_set_t;

static const char *const formats[] = {"json", "yaml"};
static format_set_t format_set = {
    formats, sizeof(formats) / sizeof(formats[0])
};
static char *format = NULL;

static bool complete_formats(
    void *userdata,
    const aparse_argument_t *arg,
    const char *prefix,
    aparse_completion_emit_fn emit,
    void *emit_userdata)
{
    const format_set_t *set = userdata;
    size_t i;

    (void)arg;
    (void)prefix;

    for(i = 0; i < set->count; i++)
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
        .userdata = &format_set,
        .completion_fn = complete_formats
    }
};
```

Callback có thể tạo gợi ý động, chẳng hạn từ filesystem hoặc trạng thái của ứng dụng. Hãy emit toàn bộ giá trị ứng viên; aparse sẽ lọc chúng theo tiền tố hiện tại. Trả về `false` nếu quá trình tạo gợi ý thất bại. Callback nhận `userdata`, vì vậy có thể dùng chung context của ứng dụng cho xác thực và hoàn tất.

Sau khi phân tích các từ hoàn chỉnh đứng trước từ đang được hoàn tất, gọi `aparse_print_completion(&result, current_word, &config)`. Hàm này tìm option và subcommand từ chuỗi scope đã phân tích, bao gồm cả các định nghĩa nằm trong `APARSE_ARGUMENT_EXTENSION`, rồi ghi các ứng viên được phân tách bằng NUL ra stdout.

Tạo mã đăng ký Bash bằng `--completion-script=bash`, sau đó kích hoạt trong shell hiện tại:

```bash
eval "$(myapp --completion-script=bash)"
```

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

Parser Windows hỗ trợ argument có dấu ngoặc kép và quy tắc dấu gạch chéo ngược được dùng trong dòng lệnh Windows.

## Cấu hình

`aparse_default_config` cung cấp:

- `malloc`, `realloc` và `free`
- Help: `-h` và `--help`
- Version: `-v` và `--version`
- Script hoàn tất shell: `--completion-script SHELL` (hiện hỗ trợ Bash)

`aparse_config_t` tùy chỉnh có thể đặt trigger help/version riêng, callback allocator và userdata của allocator. Callback `realloc` và `free` là bắt buộc. Nếu không cung cấp `malloc`, việc cấp phát sẽ dùng `realloc(userdata, NULL, size)`.

Đặt thành viên `shortopt` hoặc `longopt` của một built-in action thành `NULL` để tắt cách viết trigger tương ứng.

## Trạng thái và chẩn đoán

Parser chia trạng thái thành hai tầng:

- `aparse_error_t`: lỗi API, cấp phát, đặc tả hoặc lỗi nội bộ.
- `aparse_user_error_t`, được lưu trong `result.user_error`: tình trạng đầu vào dòng lệnh và luồng điều khiển.

Một số user outcome thường gặp:

- `APARSE_UERR_BUILTIN_ACTION`: một trigger tích hợp (help, version hoặc completion script) đã khớp.
- `APARSE_UERR_MISSING_VALUE`
- `APARSE_UERR_INVALID_VALUE`
- `APARSE_UERR_VALUE_OVERFLOW`
- `APARSE_UERR_VALUE_UNDERFLOW`
- `APARSE_UERR_VERIFICATION`
- `APARSE_UERR_UNEXPECTED_ARGUMENT`
- `APARSE_UERR_MISSING_POSITIONAL`
- `APARSE_UERR_UNKNOWN_COMMAND`

Lấy chuỗi mô tả bằng:

```c
aparse_strerror(status);
aparse_user_strerror(result.user_error);
```

Các hàm xuất thông tin chẩn đoán:

```c
aparse_print_usage(&result);
aparse_print_error(&result);
aparse_print_help(&result, &aparse_default_config);
```

Mặc định, output được ghi ra stderr. Biên dịch với `APARSE_PRINT_TO_STDOUT` để chuyển output của parser sang stdout, hoặc dùng `APARSE_NO_ANSI_ESCAPE` để tắt mã ANSI.

## Vòng đời và dọn dẹp

Định nghĩa argument được tham chiếu trực tiếp và phải còn hợp lệ khi đọc kết quả. Token đầu vào được sao chép vào `result.cmdline` và còn hợp lệ cho đến khi gọi `aparse_destroy_result()`.

Khởi tạo result bằng `{0}` và hủy sau khi sử dụng:

```c
aparse_result_t result = {0};
/* phân tích */
aparse_destroy_result(&result, &aparse_default_config);
```

Truyền cùng cấu hình allocator đã dùng khi phân tích cho `aparse_destroy_result()`. Có thể đọc result an toàn cho đến khi hủy nó.

## Ví dụ

Ví dụ đầy đủ có thể chạy được nằm trong [`example/example.c`](example/example.c).

Tham chiếu API và mô tả hành vi chi tiết nằm trong [`DOCS.vi.md`](DOCS.vi.md).
