# ۲. گرامر B-Minor و تحلیلگر نحوی

## ۲.۱ راهبرد تحلیل

راهبرد انتخاب‌شده **LL(1) بالا به پایین** است که به شکل **تحلیلگر بازگشتی نزولی (Recursive-Descent)** دستی پیاده‌سازی شده است (`src/parser/parser.cpp`). برای هر غیرپایانه‌ی گرامر یک تابع `parseXxx` وجود دارد:

| ساختار EBNF | معادل در کد |
|---|---|
| `A = B C` (دنباله) | فراخوانی پشت‌سرهم `parseB(); parseC();` |
| `A = B \| C` (انتخاب) | `switch` یا `if` روی توکن جاری (یک توکن پیش‌نگری) |
| `[ B ]` (اختیاری) | `if (FIRST(B) شامل توکن جاری است) parseB();` |
| `{ B }` (تکرار) | `while (FIRST(B) شامل توکن جاری است) parseB();` |
| پایانه‌ی `"x"` | `expect(TokenKind::X, ...)` |

دلایل انتخاب: گرامر B-Minor پس از حذف بازگشت چپ تقریباً به‌طور کامل LL(1) است؛ کد مستقیماً از روی گرامر قابل خواندن است (در جلسه‌ی تحویل می‌شود هر تابع را با قاعده‌ی متناظرش تطبیق داد)؛ و پیام‌های خطای دقیق و بازیابی Panic-Mode در تحلیلگر دستی ساده‌تر از جدول LALR است.

## ۲.۲ گرامر کامل (EBNF)

نمادگذاری: `=` تعریف، `|` انتخاب، `[ ]` اختیاری (صفر یا یک بار)، `{ }` تکرار (صفر یا چند بار)، `( )` گروه‌بندی، `"..."` پایانه‌ی لفظی و `;` پایان قاعده. پایانه‌های بزرگ (`IDENT`، `INT_LIT`، `CHAR_LIT`، `STRING_LIT`، `EOF`) توکن‌های تعریف‌شده در [01-lexical-spec.md](01-lexical-spec.md) هستند.

```ebnf
(* ===================== ساختار برنامه و اعلان‌ها ===================== *)
program        = { decl } EOF ;

decl           = IDENT ":" ( func_rest | var_rest ) ;
var_rest       = type [ "=" initializer ] ";" ;
func_rest      = "function" type "(" [ param_list ] ")" ( ";" | "=" block ) ;
                 (* ";" یعنی prototype و "= block" یعنی تعریف تابع *)

param_list     = param { "," param } ;
param          = IDENT ":" type ;

type           = "integer" | "boolean" | "char" | "string" | "void"
               | "array" "[" [ expr ] "]" type ;
                 (* "array []" فقط برای پارامترها معنا دارد؛ بررسی آن معنایی است *)

initializer    = expr
               | "{" [ initializer { "," initializer } ] "}" ;

(* ============================== دستورها ============================== *)
block          = "{" { stmt } "}" ;

stmt           = decl                    (* با "IDENT :" شروع می‌شود *)
               | if_stmt
               | for_stmt
               | print_stmt
               | return_stmt
               | block
               | expr ";" ;

if_stmt        = "if" "(" expr ")" stmt [ "else" stmt ] ;
for_stmt       = "for" "(" [ expr ] ";" [ expr ] ";" [ expr ] ")" stmt ;
print_stmt     = "print" [ expr_list ] ";" ;
return_stmt    = "return" [ expr ] ";" ;
expr_list      = expr { "," expr } ;

(* ========================= عبارات (کم‌تقدم به پرتقدم) ========================= *)
expr           = assignment ;
assignment     = logic_or [ "=" assignment ] ;              (* راست‌به‌چپ؛ سمت چپ باید lvalue باشد *)
logic_or       = logic_and { "||" logic_and } ;
logic_and      = comparison { "&&" comparison } ;
comparison     = additive { comp_op additive } ;
comp_op        = "<" | "<=" | ">" | ">=" | "==" | "!=" ;
additive       = multiplicative { ( "+" | "-" ) multiplicative } ;
multiplicative = exponent { ( "*" | "/" | "%" ) exponent } ;
exponent       = unary [ "^" exponent ] ;                   (* راست‌به‌چپ *)
unary          = ( "-" | "!" ) unary
               | postfix ;
postfix        = primary { "[" expr "]"                     (* اندیس آرایه *)
                         | "(" [ expr_list ] ")"            (* فراخوانی تابع *)
                         | "++" | "--" } ;
primary        = IDENT | INT_LIT | CHAR_LIT | STRING_LIT | "true" | "false"
               | "(" expr ")" ;
```

`while` در این گرامر نیست، چون طبق کتاب فقط کلمه‌ی رزرو است. Parser با دیدن آن خطا گزارش می‌کند (بخش ۲.۷).

### جدول تقدم و شرکت‌پذیری

از بالا به پایین، تقدم کم می‌شود. هر سطح یک غیرپایانه از گرامر بالاست.

| سطح | عملگرها | شرکت‌پذیری | غیرپایانه |
|---|---|---|---|
| ۱ | `()` گروه‌بندی، `[]` اندیس، `f()` فراخوانی، `++` `--` پسوندی | چپ | `postfix`، `primary` |
| ۲ | `-` یکانی، `!` | راست (پیشوندی) | `unary` |
| ۳ | `^` | **راست** | `exponent` |
| ۴ | `*` `/` `%` | چپ | `multiplicative` |
| ۵ | `+` `-` | چپ | `additive` |
| ۶ | `<` `<=` `>` `>=` `==` `!=` | چپ | `comparison` |
| ۷ | `&&` | چپ | `logic_and` |
| ۸ | `\|\|` | چپ | `logic_or` |
| ۹ | `=` | **راست** | `assignment` |

نکته‌ها:

- جدول کتاب `-` و `!` یکانی را بالاتر از `^` آورده است، پس `-x^2` یعنی `(-x)^2`. پیاده‌سازی از کتاب پیروی می‌کند.
- کتاب `&&` و `||` را در یک سطر آورده ولی گفته تقدم‌ها «مثل C» است؛ در C، `&&` قوی‌تر از `||` است و همین انتخاب شده: `a || b && c` یعنی `a || (b && c)`.
- `2^3^2` یعنی `2^(3^2)` (توان راست‌به‌چپ است) و `a = b = c` یعنی `a = (b = c)`.

## ۲.۳ گرامر اولیه با بازگشت چپ

اگر گرامر را مستقیماً از جدول تقدم و به صورت BNF بنویسیم، شکل طبیعی آن **بازگشتی چپ** است:

```bnf
<decl_list>      ::= <decl_list> <decl> | ε
<stmt_list>      ::= <stmt_list> <stmt> | ε
<param_list>     ::= <param_list> "," <param> | <param>
<expr_list>      ::= <expr_list> "," <expr> | <expr>

<assignment>     ::= <lvalue> "=" <assignment> | <logic_or>
<logic_or>       ::= <logic_or> "||" <logic_and> | <logic_and>
<logic_and>      ::= <logic_and> "&&" <comparison> | <comparison>
<comparison>     ::= <comparison> <comp_op> <additive> | <additive>
<additive>       ::= <additive> "+" <multiplicative>
                   | <additive> "-" <multiplicative>
                   | <multiplicative>
<multiplicative> ::= <multiplicative> "*" <exponent>
                   | <multiplicative> "/" <exponent>
                   | <multiplicative> "%" <exponent>
                   | <exponent>
<exponent>       ::= <unary> "^" <exponent> | <unary>
<unary>          ::= "-" <unary> | "!" <unary> | <postfix>
<postfix>        ::= <postfix> "[" <expr> "]"
                   | <postfix> "(" <args> ")"
                   | <postfix> "++" | <postfix> "--"
                   | <primary>
<lvalue>         ::= IDENT | <lvalue> "[" <expr> "]"
```

قواعدی مثل `<additive> ::= <additive> "+" ...` بازگشت چپ مستقیم دارند: تابع `parseAdditive` باید اول خودش را صدا بزند و بدون مصرف هیچ توکنی در حلقه‌ی بی‌پایان می‌افتد. پس این گرامر برای Recursive-Descent مناسب نیست. (این گرامر بازگشت چپ غیرمستقیم ندارد: هر زنجیره‌ی `A ⇒ B ⇒ ... ⇒ A` از سطوح پایین‌تر فقط از مسیر `"(" expr ")"` یا `"[" expr "]"` می‌گذرد که ابتدا یک پایانه مصرف می‌کند.)

## ۲.۴ حذف بازگشت چپ

قاعده‌ی کلی برای بازگشت چپ مستقیم:

```
A → A α₁ | ... | A αₙ | β₁ | ... | βₘ
          ⇓
A  → β₁ A' | ... | βₘ A'
A' → α₁ A' | ... | αₙ A' | ε
```

که در EBNF همان `A = ( β₁ | ... | βₘ ) { α₁ | ... | αₙ }` است.

### مثال: `additive`

```
additive  → additive "+" multiplicative | additive "-" multiplicative | multiplicative

  α₁ = "+" multiplicative ,  α₂ = "-" multiplicative ,  β = multiplicative

additive  → multiplicative additive'
additive' → "+" multiplicative additive'
          | "-" multiplicative additive'
          | ε

EBNF:  additive = multiplicative { ( "+" | "-" ) multiplicative } ;
```

همین تبدیل برای `logic_or`، `logic_and`، `comparison`، `multiplicative`، `postfix` و فهرست‌ها انجام شده است:

| قاعده‌ی بازگشتی چپ | پس از حذف (EBNF) |
|---|---|
| `decl_list → decl_list decl \| ε` | `{ decl }` |
| `stmt_list → stmt_list stmt \| ε` | `{ stmt }` |
| `param_list → param_list "," param \| param` | `param { "," param }` |
| `logic_or → logic_or "\|\|" logic_and \| logic_and` | `logic_and { "\|\|" logic_and }` |
| `comparison → comparison comp_op additive \| additive` | `additive { comp_op additive }` |
| `postfix → postfix "[" expr "]" \| ... \| primary` | `primary { "[" expr "]" \| "(" [args] ")" \| "++" \| "--" }` |

### حفظ شرکت‌پذیری چپ

قاعده‌ی `A'` به‌ظاهر بازگشتی راست است. اگر درخت را مستقیماً از روی آن بسازیم، `a - b - c` به اشتباه `a - (b - c)` می‌شود. برای جلوگیری، حلقه‌ی `while` در کد درخت را **از چپ** می‌سازد:

```cpp
ExprPtr e = parseMultiplicative();                 // a
while (check(Plus) || check(Minus)) {
    Token op = advance();
    e = BinaryExpr(op, e, parseMultiplicative());  // ((a - b) - c)
}
```

برای `^` و `=` که راست‌به‌چپ‌اند، بازگشت راست حفظ شده است (`exponent = unary [ "^" exponent ]`)، پس درخت خودبه‌خود از راست ساخته می‌شود.

## ۲.۵ فاکتورگیری چپ

اگر دو گزینه‌ی یک قاعده پیشوند مشترک داشته باشند، با یک توکن پیش‌نگری نمی‌شود بینشان انتخاب کرد. این موارد فاکتورگیری شده‌اند:

```
exponent → unary "^" exponent | unary
   ⇒  exponent = unary [ "^" exponent ] ;

if_stmt → "if" "(" expr ")" stmt | "if" "(" expr ")" stmt "else" stmt
   ⇒  if_stmt = "if" "(" expr ")" stmt [ "else" stmt ] ;

func_rest → "function" type "(" [params] ")" ";"
          | "function" type "(" [params] ")" "=" block
   ⇒  func_rest = "function" type "(" [ param_list ] ")" ( ";" | "=" block ) ;

decl → IDENT ":" "function" ... | IDENT ":" type ...
   ⇒  decl = IDENT ":" ( func_rest | var_rest ) ;
```

### قاعده‌ی انتساب: «گرامر پوششی»

قاعده‌ی دقیق `assignment → lvalue "=" assignment | logic_or` با هیچ k ثابتی LL(k) نیست، چون `lvalue` می‌تواند هر طولی داشته باشد (`a[i][f(j)+1][...]`) و تا رسیدن به `=` نمی‌دانیم کدام گزینه درست است. راه‌حل استاندارد این است که از یک **گرامر پوششی** (covering grammar) استفاده کنیم:

```
assignment = logic_or [ "=" assignment ] ;
```

این گرامر زبانی بزرگ‌تر (مثلاً `3 = x`) را می‌پذیرد. سپس در `parseAssignment` بررسی می‌شود که سمت چپ واقعاً `Identifier` یا `IndexExpr` باشد و در غیر این صورت خطای نحوی گزارش می‌شود. این همان روشی است که کامپایلرهای C و Java هم به کار می‌برند.

## ۲.۶ مجموعه‌های FIRST و FOLLOW و بررسی LL(1)

### FIRST

| غیرپایانه | FIRST |
|---|---|
| `primary`، `postfix` | `IDENT INT_LIT CHAR_LIT STRING_LIT true false (` |
| `unary` … `expr`، `assignment` | FIRST(`primary`) ∪ { `-` , `!` } |
| `type` | `integer boolean char string void array` |
| `initializer` | FIRST(`expr`) ∪ { `{` } |
| `decl`، `param` | `IDENT` |
| `stmt` | `IDENT if for print return {` ∪ FIRST(`expr`) |
| `program` | `IDENT EOF` |

### FOLLOW

| غیرپایانه | FOLLOW |
|---|---|
| `expr`، `assignment`، `logic_or` | `) ] ; , }` |
| `logic_and` | `\|\|` ∪ FOLLOW(`logic_or`) |
| `comparison` | `&&` ∪ FOLLOW(`logic_and`) |
| `additive` | `< <= > >= == !=` ∪ FOLLOW(`comparison`) |
| `multiplicative` | `+ -` ∪ FOLLOW(`additive`) |
| `exponent`، `unary`، `postfix` | `* / %` ∪ FOLLOW(`multiplicative`) و برای `unary`/`postfix` همچنین `^` |
| `type` | `= ; ( , )` |
| `stmt` | FIRST(`stmt`) ∪ { `}` , `else` } |

(`}` در FOLLOW(`expr`) از `initializer` می‌آید: `{1, 2}`.)

### بررسی تعارض‌ها

برای هر انتخاب، مجموعه‌های FIRST گزینه‌ها باید جدا از هم باشند. برای هر بخش اختیاری یا تکراری `[B]` یا `{B}` هم FIRST(`B`) باید با FOLLOW آن نقطه اشتراک نداشته باشد.

| نقطه‌ی تصمیم | مجموعه‌ها | نتیجه |
|---|---|---|
| `func_rest \| var_rest` | `{function}` در برابر FIRST(`type`) | جدا ✓ |
| گزینه‌های `type` | شش کلمه‌ی کلیدی متفاوت | جدا ✓ |
| `initializer` | `{` در برابر FIRST(`expr`) | جدا ✓ |
| `( ";" \| "=" block )` | `;` در برابر `=` | جدا ✓ |
| `[ "=" initializer ]` در `var_rest` | `=` در برابر FOLLOW = `;` | جدا ✓ |
| `{ stmt }` در `block` | FIRST(`stmt`) در برابر `}` | جدا ✓ |
| `[ expr ]` در `for` و `return` | FIRST(`expr`) در برابر `;` و `)` | جدا ✓ |
| `[ "=" assignment ]` | `=` در برابر FOLLOW(`expr`) = `) ] ; , }` | جدا ✓ |
| حلقه‌های `{ op operand }` | مثلاً `+ -` در برابر FOLLOW(`additive`) | جدا ✓ |
| `[ "^" exponent ]` | `^` در برابر FOLLOW(`exponent`) | جدا ✓ |
| `unary` | `- !` در برابر FIRST(`postfix`) | جدا ✓ (`--` توکن جداگانه است) |
| حلقه‌ی `postfix` | `[ ( ++ --` در برابر FOLLOW(`postfix`) | جدا ✓ |
| **`stmt`: `decl` و `expr ";"`** | هر دو شامل `IDENT` | **تعارض ✗** (حل در ۲.۷) |
| **`[ "else" stmt ]`** | `else` ∈ FOLLOW(`stmt`) | **تعارض ✗** (else معلق) |

## ۲.۷ حل تعارض‌های باقی‌مانده

### ۱. اعلان محلی در برابر عبارت: LL(2)

هر دو با `IDENT` شروع می‌شوند: `x: integer = 1;` و `x = 1;`. اما در اعلان، توکن دوم **همیشه** `:` است و در هیچ عبارتی `:` بعد از شناسه نمی‌آید. بنابراین با **دو توکن پیش‌نگری** انتخاب قطعی است:

```cpp
case TokenKind::Identifier:
    if (lookahead(1).is(TokenKind::Colon))   // LL(2): "x :" شروع اعلان است
        return DeclStmt(parseDecl(false));
    break;                                    // در غیر این صورت: expr ";"
```

این تنها نقطه‌ای از گرامر است که به k = 2 نیاز دارد. حذف آن با فاکتورگیری ممکن است (`stmt → IDENT stmt_tail`)، ولی ادامه‌ی یک عبارت که با شناسه شروع شده از همه‌ی سطوح تقدم می‌گذرد و گرامر بسیار ناخوانا می‌شود. صورت پروژه LL(k) را مجاز دانسته است.

### ۲. else معلق (Dangling Else)

در `if (a) if (b) s1; else s2;` دو درخت تجزیه وجود دارد، پس گرامر مبهم است و هیچ گرامر LL(1) معادلی ندارد. قانون زبان‌های C-مانند این است که **`else` به نزدیک‌ترین `if` تعلق دارد**. `parseIf` بعد از تحلیل `stmt`، اگر توکن جاری `else` باشد آن را حریصانه مصرف می‌کند؛ پس `else` به `if` درونی می‌چسبد. این کار معادل ترجیح shift بر reduce در تحلیلگرهای LR است. تست `parser_dangling_else_binds_to_nearest_if` و فایل `tests/golden/statements.bminor` این رفتار را بررسی می‌کنند.

### ۳. `while`

`while` در فهرست کلمات کلیدی کتاب هست ولی دستور زبان نیست. Parser خطا گزارش می‌کند و برای اینکه بقیه‌ی تابع از دست نرود، `while (c) s` را مثل `for (; c ;) s` تحلیل می‌کند.

## ۲.۸ ویژگی‌های مستقل از متن و وابسته به متن

گرامر مستقل از متن فقط شکل برنامه را تعیین می‌کند. این قواعد B-Minor وابسته به متن هستند و در فاز ۲ (تحلیل معنایی) بررسی می‌شوند؛ Parser در فاز ۱ آن‌ها را عمداً می‌پذیرد:

- نوع دو طرف عملگرها و انتساب باید سازگار باشد و تبدیل ضمنی وجود ندارد.
- نام باید قبل از استفاده اعلان شده باشد و در یک حوزه دو بار اعلان نشود.
- مقداردهی اولیه‌ی متغیرهای سراسری و اندازه‌ی آرایه باید ثابت باشد.
- `void` فقط به‌عنوان نوع بازگشتی تابع معتبر است و `array []` بدون اندازه فقط در پارامترها.
- نوع بازگشتی تابع یکی از چهار نوع اتمی یا `void` است و `main` باید `integer` برگرداند.
- نوع عبارت `return` باید با نوع بازگشتی تابع یکی باشد.

دو محدودیت ساده‌ی ساختاری در خود Parser بررسی می‌شوند: سمت چپ `=` باید lvalue باشد (بخش ۲.۵) و تعریف تابع داخل تابع دیگر مجاز نیست.
