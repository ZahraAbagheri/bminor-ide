
# B-Minor IDE — فاز اول و دوم

## تحلیل لغوی، تحلیل نحوی، تحلیل معنایی و تکمیل خودکار کد

پروژه درس اصول طراحی کامپایلر — دانشکده ریاضی و علوم کامپیوتر، دانشگاه صنعتی امیرکبیر (پاییز ۱۴۰۵)

این پروژه بخش جلویی (Front-End) یک کامپایلر برای زبان B-Minor را با استفاده از C++17 و کتابخانه استاندارد پیاده‌سازی می‌کند.

مشخصات زبان بر اساس پیوست B کتاب Introduction to Compilers and Language Design نوشته Douglas Thain است.

فاز دوم بر پایه پیاده‌سازی فاز اول توسعه یافته است و تاریخچه Git پروژه حفظ شده است.

## ۱. معماری پروژه

```text
Source Code
     |
     v
   Lexer
     |
     v
   Tokens
     |
     v
   Parser
     |
     v
    AST
     |
     v
 Name Resolver ----> Symbol Table
     |
     v
 Type Checker
     |
     +----------> Code Completion
     |
     v
 Diagnostics

Highlighter ----> ANSI / HTML
```

خطاهای مراحل مختلف در DiagnosticEngine جمع‌آوری می‌شوند.

## ۲. قابلیت‌های فاز اول

- تحلیل لغوی با DFA دستی
- قاعده طولانی‌ترین تطبیق
- اولویت کلمات کلیدی بر شناسه‌ها
- ثبت موقعیت توکن‌ها
- تشخیص خطاهای لغوی
- تحلیل نحوی Recursive-Descent
- گرامر EBNF و تحلیل FIRST/FOLLOW
- رعایت تقدم و شرکت‌پذیری عملگرها
- ساخت درخت نحو انتزاعی (AST)
- خروجی متنی و Graphviz
- بازیابی خطا با Panic-Mode
- رنگ‌آمیزی نحوی در ترمینال
- تولید خروجی HTML/CSS مستقل

## ۳. قابلیت‌های فاز دوم

### ۳.۱. Symbol Table و Scope

جدول نمادها اطلاعات مربوط به شناسه‌های برنامه را ذخیره می‌کند.

اطلاعات هر نماد شامل موارد زیر است:

- نام نماد
- نوع نماد
- نوع داده
- محدوده تعریف
- موقعیت تعریف
- موقعیت ارجاعات
- امضای تابع
- وضعیت مقداردهی اولیه
- وضعیت استفاده از نماد

محدوده‌ها به صورت سلسله‌مراتبی سازمان‌دهی می‌شوند.

امکانات:

- Global Scope
- Function Scope
- Block Scope
- Nested Scopes
- Parent Scope Lookup
- Shadowing
- Sibling Scope Isolation

### ۳.۲. Name Resolution

تحلیل شناسه‌ها با استفاده از دو مرحله انجام می‌شود:

1. ثبت اعلان‌های سراسری
2. بررسی اعلان‌ها و ارجاعات برنامه

امکانات:

- تشخیص شناسه تعریف‌نشده
- تشخیص تعریف تکراری
- تشخیص پارامتر تکراری
- بررسی Shadowing
- پشتیبانی از ارجاع پیشرو به توابع فقط پس از اعلان Prototype معتبر
- رد استفاده از متغیر سراسری پیش از اعلان آن
- بررسی سازگاری Function Prototype
- اتصال شناسه‌ها به نمادهای متناظر
- ثبت ارجاعات شناسه‌ها

### ۳.۳. Type Checking

تحلیلگر نوع، سازگاری نوع داده‌ها را در گره‌های AST بررسی می‌کند.

انواع داده:

- integer
- boolean
- char
- string
- void
- array
- function

بررسی‌های پیاده‌سازی‌شده:

- سازگاری نوع در انتساب
- نوع مقدار اولیه متغیر
- عملگرهای حسابی
- عملگرهای منطقی
- عملگرهای مقایسه‌ای
- نوع مقدار بازگشتی تابع
- تعداد آرگومان‌های تابع
- نوع آرگومان‌های تابع
- نوع شرط if
- نوع شرط for
- نوع اندیس آرایه
- بررسی محدوده برخی اندیس‌های ثابت
- سازگاری عناصر مقدار اولیه آرایه

### ۳.۴. Auto-Completion

موتور تکمیل خودکار کد بر اساس محدوده و اطلاعات جدول نمادها پیشنهاد تولید می‌کند.

امکانات:

- پیشنهاد شناسه‌های قابل دسترسی
- فیلتر پیشنهادها بر اساس Prefix
- در نظر گرفتن محدوده والد
- حذف نمادهای خارج از محدوده
- پیشنهاد انواع داده
- اولویت‌بندی بر اساس نوع مورد انتظار
- تشخیص موقعیت مکان‌نما در Comment، String و Character Literal و توقف پیشنهاد در این بخش‌ها
- پیشنهاد نوع متناسب با محل اعلان، نوع بازگشتی و نوع عنصر آرایه
- استفاده از اطلاعات امضای توابع
- ارائه پیشنهاد در نمونه‌هایی از کد ناقص

موقعیت مکان‌نما به صورت Byte Offset با شماره‌گذاری از صفر دریافت می‌شود.

### ۳.۵. Diagnostics

سامانه گزارش خطا، پیام‌های مراحل مختلف تحلیل را جمع‌آوری می‌کند.

سطوح پیام:

| Severity | توضیح |
|---|---|
| Error | خطای برنامه |
| Warning | هشدار |
| Info | پیام اطلاع‌رسانی |
| Note | توضیح تکمیلی |

نمونه پیام‌ها:

- Undefined Identifier
- Duplicate Declaration
- Assignment Type Mismatch
- Return Type Mismatch
- Argument Type Mismatch
- Wrong Number of Arguments
- Array Index Out of Bounds
- Shadowing
- Unused Variable
- Uninitialized Variable

خروجی ساختاریافته JSON شامل اطلاعاتی مانند موارد زیر است:

- severity
- phase
- message
- file
- line
- column
- length

## ۴. پیش‌نیازها

- کامپایلر سازگار با C++17
- CMake نسخه 3.14 یا بالاتر
- Git برای مدیریت نسخه‌ها
- Ninja در صورت استفاده از Ninja Generator

پروژه به کتابخانه خارجی وابسته نیست.

## ۵. ساخت پروژه

### Linux و macOS

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

### Windows با MSYS2 UCRT64

نصب ابزارهای موردنیاز:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
```

ساخت پروژه:

```bash
cmake -S . -B build-phase2 -G Ninja
cmake --build build-phase2
```

اجرای تست‌ها:

```bash
ctest --test-dir build-phase2 --output-on-failure
```

اجرای مستقیم تست‌های واحد:

```bash
./build-phase2/bminor_tests.exe
```

### ساخت با Makefile

```bash
make
make test
```

Makefile برای پشتیبانی از فایل‌های فاز دوم، سیستم‌عامل Windows و مسیرهای دارای فاصله به‌روزرسانی شده است.

ساخت پروژه و اجرای تمام ۱۱۴ تست واحد و ۶ تست Golden با GNU Make 4.4.1 در محیط MSYS2 UCRT64 با موفقیت تأیید شده است.

## ۶. رابط خط فرمان

```text
bminor [options] <file.bminor | ->
```

| Option | کاربرد |
|---|---|
| --tokens | نمایش توکن‌ها |
| --ast | نمایش AST |
| --ast-dot FILE | ذخیره AST با فرمت Graphviz |
| --highlight | رنگ‌آمیزی نحوی |
| --html FILE | تولید خروجی HTML |
| --check | اجرای تحلیل معنایی |
| --diagnostics-json | نمایش پیام‌ها در قالب JSON |
| --complete OFFSET | پیشنهاد تکمیل خودکار |
| --hover OFFSET | نمایش اطلاعات نماد در موقعیت مکان‌نما |
| --line-numbers | نمایش شماره خطوط |
| --colors=256 | پالت ۲۵۶ رنگ |
| --colors=16 | پالت ۱۶ رنگ |
| --no-color | غیرفعال کردن رنگ |
| --quiet | غیرفعال کردن چاپ پیام‌ها |
| --help | نمایش راهنما |
| --version | نمایش نسخه |

## ۷. نمونه‌های اجرا

دستورات زیر برای محیط MSYS2 UCRT64 نوشته شده‌اند.

### تحلیل لغوی

```bash
./build-phase2/bminor.exe --tokens examples/factorial.bminor
```

### نمایش AST

```bash
./build-phase2/bminor.exe --ast examples/factorial.bminor
```

### تحلیل معنایی

```bash
./build-phase2/bminor.exe --check examples/factorial.bminor
```

### گزارش خطا به صورت JSON

```bash
./build-phase2/bminor.exe --diagnostics-json examples/errors.bminor
```

### تکمیل خودکار کد

```bash
./build-phase2/bminor.exe --complete 20 examples/factorial.bminor
```

### نمایش اطلاعات نماد (Hover Information)

موقعیت باید Offset بایتی صفرمبنا روی نام شناسه باشد:

```bash
./build-phase2/bminor.exe --hover 42 examples/factorial.bminor
```

خروجی شامل نام، دسته نماد، نوع، محل اعلان، امضای تابع (در صورت وجود) و تعداد ارجاعات است. بازه شناسه به‌صورت نیمه‌باز در نظر گرفته می‌شود؛ یعنی Offset باید از ابتدای شناسه تا قبل از بایت انتهایی آن باشد.

### تولید HTML

```bash
./build-phase2/bminor.exe --html showcase.html examples/showcase.bminor
```

### دریافت ورودی از Standard Input

```bash
echo 'x: integer = 1; x: integer = 2;' | ./build-phase2/bminor.exe --check -
```

## ۸. نمونه خطاهای معنایی

### تعریف تکراری

```c
x: integer = 1;
x: integer = 2;
```

پیام:

```text
duplicate or conflicting declaration: x
```

### شناسه تعریف‌نشده

```c
main: function integer () = {
    return x;
}
```

پیام:

```text
undefined identifier: x
```

### ناسازگاری نوع

```c
main: function integer () = {
    x: integer = 10;
    x = true;
    return x;
}
```

پیام:

```text
assignment type mismatch: integer and boolean
```

### متغیر بدون مقدار اولیه

```c
main: function integer () = {
    x: integer;
    return x;
}
```

پیام:

```text
variable may be uninitialized: x
```

### متغیر استفاده‌نشده

```c
main: function integer () = {
    x: integer = 10;
    return 0;
}
```

پیام:

```text
unused variable: x
```

## ۹. ساختار پروژه

```text
bminor-ide/
|
|-- src/
|   |-- common/
|   |-- lexer/
|   |-- parser/
|   |-- ast/
|   |-- highlight/
|   |
|   |-- semantic/
|   |   |-- semantic_type.hpp
|   |   |-- symbol_table.hpp
|   |   |-- resolver.hpp
|   |   |-- resolver.cpp
|   |   |-- type_checker.hpp
|   |   |-- type_checker.cpp
|   |
|   |-- intellisense/
|   |   |-- completion.hpp
|   |   |-- completion.cpp
|   |   |-- hover.hpp
|   |   |-- hover.cpp
|   |
|   |-- main.cpp
|
|-- tests/
|   |-- golden/
|   |-- test_framework.hpp
|   |-- test_helpers.hpp
|   |-- test_main.cpp
|   |-- test_lexer.cpp
|   |-- test_parser.cpp
|   |-- test_highlighter.cpp
|   |-- test_robustness.cpp
|   |-- test_symbol_table.cpp
|   |-- test_resolver.cpp
|   |-- test_type_checker.cpp
|   |-- test_completion.cpp
|   |-- test_hover.cpp
|   |-- test_diagnostics.cpp
|
|-- examples/
|-- docs/
|-- CMakeLists.txt
|-- Makefile
|-- README.md
```

تمام بخش‌های اصلی در کتابخانه bminor_core قرار دارند و رابط خط فرمان و تست‌ها از این کتابخانه استفاده می‌کنند.

## ۱۰. تست و اعتبارسنجی

تست‌های فاز اول حفظ شده‌اند و ۵۸ تست واحد برای قابلیت‌های فاز دوم و اصلاحات جدید در نظر گرفته شده است.

| بخش | تعداد تست واحد |
|---|---:|
| تست‌های فاز اول | 74 |
| Symbol Table | 5 |
| Name Resolution | 12 |
| Type Checking | 15 |
| Auto-Completion | 15 |
| Hover | 4 |
| Diagnostics | 7 |
| مجموع | 132 |

نتیجه اجرای تست‌های واحد پس از اصلاحات:

```text
132/132 tests passed, 0 failed check(s)
```

نتیجه اجرای CTest:

```text
100% tests passed, 0 tests failed out of 7
```

CTest شامل یک گروه تست واحد و شش تست Golden است.

این نتایج مربوط به تست‌های موجود در پروژه هستند و به معنای پوشش تمام حالت‌های ممکن زبان نیستند.


## ۱۱. مستندات طراحی

### Phase 1

1. [Lexical Specification](docs/01-lexical-spec.md)
2. [Grammar](docs/02-grammar.md)
3. [AST Design](docs/03-ast.md)
4. [Error Handling](docs/04-error-handling.md)
5. [Syntax Highlighting](docs/05-highlighting.md)
6. [Testing](docs/06-testing.md)

### Phase 2

7. [Symbol Table and Scope](docs/07-symbol-table.md)
8. [Name Resolution](docs/08-name-resolution.md)
9. [Type Checking](docs/09-type-checking.md)
10. [Code Completion](docs/10-code-completion.md)
11. [Semantic Diagnostics](docs/11-semantic-diagnostics.md)


## ۱۲. تصمیم‌های طراحی زبان

- علامت منفی به عنوان عملگر یکانی تحلیل می‌شود.
- عملگر توان راست‌به‌چپ است.
- تقدم عملگرهای منطقی مطابق مشخصات زبان در نظر گرفته شده است.
- while کلمه رزروشده است، اما در دستور زبان B-Minor پشتیبانی نمی‌شود.
- طول شناسه و رشته طبق مشخصات فاز اول محدود شده است.
- تحلیل نحوی و تحلیل معنایی در مراحل جداگانه انجام می‌شوند.
- اطلاعات نوع در فاز دوم به گره‌های AST اضافه می‌شود.
- جدول نمادها مبنای تحلیل شناسه‌ها و تکمیل خودکار کد است.

## ۱۳. محدودیت‌های فعلی

- تحلیل مقداردهی اولیه، ادغام شاخه‌های if/else و اثر حلقه‌های for را به‌صورت محافظه‌کارانه بررسی می‌کند؛ با این حال تحلیل کامل جریان کنترل، مسیرهای خروج و حلقه‌های دارای شرط ثابت هنوز پیاده‌سازی نشده است.
- بررسی استفاده‌نشدن و مقداردهی اولیه عمدتاً بر متغیرهای محلی متمرکز است.
- بررسی محدوده آرایه‌ها برای همه عبارت‌های قابل محاسبه در زمان کامپایل انجام نمی‌شود.
- تشخیص نوع مورد انتظار در تکمیل خودکار بر اساس قواعد زمینه‌ای فعلی است و هنوز تحلیل کامل AST در نقطه مکان‌نما انجام نمی‌شود.
- تکمیل خودکار درون رشته‌ها و توضیحات، یک موتور مستقل مبتنی بر lexer/parser ندارد.
- Hover Information از طریق رابط خط فرمان و Offset بایتی ارائه می‌شود و هنوز رابط گرافیکی IDE وجود ندارد.
- پروژه بر بخش Front-End متمرکز است و تولید کد ماشین در محدوده پیاده‌سازی فعلی قرار ندارد.

## ۱۴. مدیریت نسخه

توسعه پروژه با Git انجام شده است.

نسخه پایه فاز اول با برچسب phase1-final مشخص شده است و قابلیت‌های فاز دوم از طریق Commitهای جداگانه به پروژه اضافه شده‌اند.

Repository:

https://github.com/ZahraAbagheri/bminor-ide
