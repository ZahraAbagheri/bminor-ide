# ۶. تست‌ها

```bash
cmake -S . -B build && cmake --build build
ctest --test-dir build --output-on-failure     # همه‌ی تست‌ها
./build/bminor_tests                           # فقط تست‌های واحد
./build/bminor_tests parser_                   # فقط تست‌هایی که نامشان شامل parser_ است
```

## ۶.۱ تست‌های واحد (`tests/test_*.cpp`)

یک چارچوب تست کوچک و بدون وابستگی (`tests/test_framework.hpp`) با ماکروهای `TEST`، `CHECK` و `CHECK_EQ` نوشته شده است. ۷۴ تست:

| فایل | موضوع |
|---|---|
| `test_lexer.cpp` | همه‌ی کلمات کلیدی، اولویت کلمه‌ی کلیدی بر شناسه، طولانی‌ترین تطبیق (`x+++y`، `a===b`)، مقدار لیترال‌ها و escapeها، توضیحات، CRLF، موقعیت‌ها (شامل ستون بعد از متن فارسی)، بازسازی متن از لکسم‌ها، و همه‌ی خطاهای لغوی |
| `test_parser.cpp` | تقدم و شرکت‌پذیری (با چاپ کاملاً پرانتزگذاری‌شده‌ی عبارت)، همه‌ی اعلان‌ها و دستورها، else معلق، خروجی AST مطابق مثال صورت پروژه، خالی‌بودن فیلد نوع، و سناریوهای بازیابی خطا |
| `test_highlighter.cpp` | کلاس هر نوع توکن، تمایز تابع و متغیر با AST، علامت خطا و warning، رنگ‌آمیزی روی AST ناقص، بازسازی دقیق متن از خروجی ANSI و HTML، ساختار HTML بدون `<script>` |
| `test_robustness.cpp` | ۳۰۰ ورودی بایت تصادفی، ۲۰۰۰ دنباله‌ی تصادفی از تکه‌های واقعی B-Minor، حذف/تکرار تک‌تک کاراکترهای یک برنامه‌ی صحیح، و ورودی‌های بیمارگونه (۱۰۰ هزار `{`، ۵۰ هزار `-`، ...). در همه‌ی این موارد همه‌ی مراحل اجرا می‌شوند و ثابت‌ها بررسی می‌شوند: توکن‌ها هم‌پوشانی ندارند، `EOF` آخر است و خروجی ANSI متن را دقیقاً بازسازی می‌کند. |

همه‌ی ورودی‌های تصادفی از seed ثابت ساخته می‌شوند، پس هر شکست قابل تکرار است.

## ۶.۲ تست‌های golden (`tests/golden/`)

برای هر `NAME.bminor` خروجی مورد انتظار در فایل‌های کنار آن ذخیره شده و بایت‌به‌بایت مقایسه می‌شود:

| فایل | دستور |
|---|---|
| `NAME.tokens` | `bminor --tokens -q NAME.bminor` |
| `NAME.ast` | `bminor --ast -q NAME.bminor` |
| `NAME.diag` | پیام‌های خطای `bminor --no-color` (خالی یعنی بدون خطا و کد خروج ۰) |
| `NAME.highlight` | `bminor --highlight -q NAME.bminor` (با کدهای ANSI) |

| مورد | محتوا |
|---|---|
| `precedence` | همه‌ی سطوح تقدم و شرکت‌پذیری |
| `declarations` | همه‌ی شکل‌های اعلان: سراسری، آرایه، آرایه‌ی دوبعدی، prototype، تابع |
| `statements` | همه‌ی دستورها، `for` خالی، else معلق، بلوک تودرتو |
| `factorial` | برنامه‌ی کامل؛ هر چهار نوع خروجی |
| `lexical_errors` | همه‌ی خطاهای لغوی |
| `syntax_errors` | ۱۵ خطای نحوی مستقل و بازیابی از همه |

مقایسه با اسکریپت `tests/golden.cmake` انجام می‌شود، پس روی ویندوز، لینوکس و مک یکسان اجرا می‌شود. اگر خروجی عمداً تغییر کرد:

```bash
cmake -DBMINOR=build/bminor -DDIR=tests/golden -DCASE=precedence -DUPDATE=1 -P tests/golden.cmake
git diff tests/golden     # قبل از commit حتماً تغییرات را بررسی کنید
```

## ۶.۳ Sanitizerها

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build-asan && ./build-asan/bminor_tests
```

همه‌ی تست‌ها (از جمله fuzz) با AddressSanitizer و UndefinedBehaviorSanitizer بدون هیچ گزارشی اجرا می‌شوند.
