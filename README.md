# B-Minor IDE — فاز اول: تحلیل لغوی، تحلیل نحوی و رنگ‌آمیزی نحوی

پروژه‌ی درس اصول طراحی کامپایلر — دانشکده ریاضی و علوم کامپیوتر، دانشگاه صنعتی امیرکبیر (پاییز ۱۴۰۵)

این مخزن بخش جلویی (Front-End) یک کامپایلر برای زبان **B-Minor** را به زبان **C++17** پیاده‌سازی می‌کند و فقط از کتابخانه‌ی استاندارد استفاده می‌کند. مشخصات زبان از **پیوست B کتاب** *Introduction to Compilers and Language Design* نوشته‌ی Douglas Thain گرفته شده است.

```
کد منبع ──► Lexer ──► توکن‌ها ──► Parser ──► AST ──► Highlighter ──► ANSI / HTML
              │                       │                   ▲
              └──── خطاهای لغوی ───────┴── خطاهای نحوی ─────┘  (همه در DiagnosticEngine)
```

## قابلیت‌ها

| بخش | توضیح |
|---|---|
| **تحلیلگر لغوی** | DFA دستی (directly-coded)، قاعده‌ی طولانی‌ترین تطبیق، اولویت کلمات کلیدی بر شناسه‌ها، ثبت نوع، لکسم و موقعیت (فایل، خط، ستون) برای هر توکن، پردازش escapeها |
| **خطاهای لغوی** | توکن `INVALID` برای هر کاراکتر ناشناخته و ادامه‌ی تحلیل؛ تشخیص رشته‌ی بسته‌نشده، توضیح بلوکی بسته‌نشده، char خالی یا چندکاراکتری، عدد با پسوند حرفی (`12abc`) و سرریز ۶۴ بیتی |
| **گرامر** | گرامر کامل B-Minor با EBNF، حذف بازگشت چپ، فاکتورگیری چپ و تحلیل FIRST/FOLLOW ([docs/02-grammar.md](docs/02-grammar.md)) |
| **تحلیلگر نحوی** | Recursive-Descent از نوع LL(1) (فقط یک نقطه با LL(2))؛ تقدم و شرکت‌پذیری طبق جدول کتاب |
| **AST** | گره‌های برگ و داخلی (`FuncDecl`، `IfStmt`، `BinaryExpr`، `CallExpr`، `ReturnStmt`، ...)، موقعیت در کد برای هر گره، فیلد نوع (فعلاً `null`)، خروجی متنی و Graphviz |
| **بازیابی خطا** | Panic-Mode با نقاط همگام‌سازی `;` و `}` و کلمات کلیدی، به‌علاوه‌ی ترمیم در سطح عبارت برای `;` و `)` جاافتاده و جلوگیری از خطاهای آبشاری |
| **رنگ‌آمیزی نحوی** | مبتنی بر AST: تشخیص نام تابع (تعریف/فراخوانی) از متغیر (تعریف/استفاده)، زیرخط قرمز برای خطاها |
| **خروجی‌ها** | ترمینال ANSI (۲۵۶ یا ۱۶ رنگ) و فایل HTML/CSS مستقل بدون JavaScript |
| **تست** | ۷۴ تست واحد، ۶ تست golden، تست fuzz؛ اجراشده با AddressSanitizer و UBSan |

## ساخت پروژه

پیش‌نیاز: یک کامپایلر C++17 (GCC 8+، Clang 7+ یا MSVC 2019+) و CMake 3.14 یا بالاتر.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure    # اجرای همه‌ی تست‌ها
```

بدون CMake (لینوکس/مک):

```bash
make            # ساخت ./bminor
make test       # تست‌های واحد + تست‌های golden
```

## نحوه‌ی استفاده

```
bminor [options] <file.bminor | ->

  --tokens             چاپ جریان توکن‌ها
  --ast                چاپ درخت نحو انتزاعی
  --ast-dot FILE       ذخیره‌ی AST با فرمت Graphviz DOT
  --highlight          چاپ کد رنگ‌آمیزی‌شده در ترمینال (حالت پیش‌فرض)
  --html FILE          ساخت صفحه‌ی HTML مستقل
  -n, --line-numbers   شماره‌ی خط در خروجی ترمینال
  --colors=256|16      پالت رنگ ANSI
  --no-color           پیام‌های خطا بدون رنگ
  -q, --quiet          چاپ‌نکردن پیام‌های خطا
```

کد خروج: `0` بدون خطا، `1` وجود خطای لغوی یا نحوی، `2` خطای استفاده یا ورودی/خروجی.

### نمونه‌ها

```bash
./build/bminor examples/showcase.bminor                 # رنگ‌آمیزی در ترمینال
./build/bminor -n --colors=16 examples/factorial.bminor
./build/bminor --html showcase.html examples/showcase.bminor
./build/bminor --ast examples/factorial.bminor
./build/bminor --ast-dot ast.dot examples/factorial.bminor && dot -Tsvg ast.dot -o ast.svg
./build/bminor --html errors.html examples/errors.bminor   # کد پر از خطا
```

برای ورودی زیر:

```c
square: function integer ( x: integer ) = {
    return x * x;   // x^2
}
```

خروجی `--tokens`:

```
LOC       CATEGORY    KIND           LEXEME
1:1       IDENT       IDENT          square
1:7       DELIMITER   COLON          :
1:9       KEYWORD     KW_FUNCTION    function
1:18      KEYWORD     KW_INTEGER     integer
...
2:21      COMMENT     LINE_COMMENT   // x^2
3:1       DELIMITER   RBRACE         }
4:1       EOF         EOF
```

خروجی `--ast` (همان قالب مثال صورت پروژه):

```
Program
  decls[0]: FuncDecl(name='square', loc=1:1)
    returnType: TypeSpec(integer, loc=1:18)
    params[0]: Param(name='x', loc=1:28)
      type: TypeSpec(integer, loc=1:31)
    body: Block(loc=1:43)
      stmts[0]: ReturnStmt(loc=2:5)
        value: BinaryExpr(op='*', loc=2:12)
          left: Identifier(name='x', loc=2:12)
          right: Identifier(name='x', loc=2:16)
```

و برای یک برنامه‌ی دارای خطا، همه‌ی خطاها گزارش می‌شوند و تحلیل متوقف نمی‌شود:

```
e.bminor:2:19: error: [syntax] expected ';' after the declaration of 'x', found identifier 'y'
  2 |     x: integer = 5
    |                   ^
e.bminor:3:13: error: [syntax] expected an expression, found '*'
  3 |     y = x + * 2;
    |             ^
2 error(s), 0 warning(s)
```

## ساختار پروژه

```
src/
  common/      source.*        فایل منبع و موقعیت (خط/ستون/آفست)
               diagnostics.*   جمع‌آوری و چاپ خطاها (بدون توقف برنامه)
  lexer/       token.*         انواع توکن، دسته‌ها و جدول کلمات کلیدی
               lexer.*         تحلیلگر لغوی (DFA دستی)
  ast/         ast.*           گره‌های AST و الگوی Visitor
               ast_printer.*   خروجی متنی و Graphviz
  parser/      parser.*        تحلیلگر نحوی بازگشتی نزولی + Panic-Mode
  highlight/   highlighter.*   دسته‌بندی رنگ‌ها بر اساس توکن + AST + خطاها
               ansi_renderer.* خروجی ترمینال
               html_renderer.* خروجی HTML/CSS
  main.cpp                     رابط خط فرمان
tests/         تست‌های واحد، fuzz و golden
examples/      برنامه‌های نمونه (صحیح و دارای خطا)
docs/          مستندات طراحی
```

هر مرحله فقط به مرحله‌ی قبل وابسته است: Lexer چیزی از Parser نمی‌داند، Parser فقط `Token` را می‌شناسد، و Highlighter فقط توکن‌ها، AST و فهرست خطاها را می‌خواند. همه‌ی بخش‌ها در کتابخانه‌ی `bminor_core` هستند و برنامه‌ی خط فرمان و تست‌ها هر دو از همان کتابخانه استفاده می‌کنند.

## مستندات

1. [مشخصات لغوی: عبارات منظم، DFA، طولانی‌ترین تطبیق و اولویت](docs/01-lexical-spec.md)
2. [گرامر EBNF، حذف بازگشت چپ و تحلیل LL(1)](docs/02-grammar.md)
3. [طراحی AST](docs/03-ast.md)
4. [مدیریت و بازیابی خطا](docs/04-error-handling.md)
5. [رنگ‌آمیزی نحوی و قالب‌های خروجی](docs/05-highlighting.md)
6. [تست‌ها](docs/06-testing.md)

## تصمیم‌های مهم درباره‌ی زبان

مشخصات کتاب در چند جا دقیق نیست. تصمیم‌های این پیاده‌سازی (با دلیل، در مستندات):

- عدد صحیح فقط `[0-9]+` است و علامت منفی همیشه عملگر یکانی است؛ وگرنه `x-1` به‌اشتباه `x` و `-1` توکن می‌شد.
- طبق جدول کتاب، `-` و `!` یکانی از `^` قوی‌ترند (`-x^2` یعنی `(-x)^2`) و `^` راست‌به‌چپ است.
- `&&` از `||` قوی‌تر است، چون کتاب می‌گوید تقدم عملگرها مثل C است.
- escapeها طبق کتاب: فقط `\n` و `\0` خاص‌اند و `\x` یعنی خود `x`. برای `\t` و موارد مشابه یک warning داده می‌شود.
- `while` کلمه‌ی رزرو است ولی دستور زبان نیست. Parser خطا می‌دهد ولی آن را مثل `for(;cond;)` تحلیل می‌کند تا بقیه‌ی تابع از دست نرود.
- طول شناسه و رشته حداکثر ۲۵۶ کاراکتر است (طبق کتاب).

بررسی‌های وابسته به متن (تطابق نوع‌ها، ثابت‌بودن مقداردهی سراسری، `void` فقط برای نوع بازگشتی و ...) عمداً به فاز دوم (تحلیل معنایی) سپرده شده‌اند.
