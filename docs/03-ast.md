# ۳. طراحی درخت نحو انتزاعی (AST)

تعریف کامل در `src/ast/ast.hpp` است.

## ۳.۱ اصول طراحی

- **گره‌های برگ** عناصر پایانی زبان هستند: `Identifier`، `IntLiteral`، `CharLiteral`، `StringLiteral` و `BoolLiteral`.
- **گره‌های داخلی** ساختارهای نحوی هستند: اعلان‌ها، دستورها و عملگرها.
- **موقعیت:** هر گره در فیلد `loc` فایل، خط، ستون و آفست **اولین توکن** خود را نگه می‌دارد. این اطلاعات بعداً برای گزارش خطا، «رفتن به تعریف» و hover در IDE استفاده می‌شود. گره‌های عملگر موقعیت خود عملگر را هم در `opLoc` دارند.
- **اطلاعات نوع:** همه‌ی گره‌ها فیلد `type` (از نوع `shared_ptr<const SemanticType>`) دارند. Parser آن را `null` می‌گذارد و تحلیلگر معنایی در فاز ۲ آن را پر می‌کند. `SemanticType` در فاز ۱ فقط forward-declare شده است، تا AST به سیستم نوع وابسته نباشد.
- **مالکیت:** فرزندان با `std::unique_ptr` نگه داشته می‌شوند، پس آزادسازی حافظه خودکار است و درخت هیچ اشاره‌گر خام مالکی ندارد. فرزند `null` یعنی «وجود ندارد»؛ مثلاً `else` ندارد، یا تابع prototype است و بدنه ندارد.
- **پیمایش:** با **الگوی Visitor** (dispatch دوگانه): `node.accept(v)` متد `v.visit(node)` متناسب با نوع واقعی گره را صدا می‌زند. کلاس `RecursiveVisitor` همه‌ی فرزندان را به ترتیب متن می‌پیماید. Highlighter و AST printer هر دو از Visitor استفاده می‌کنند و تحلیلگر معنایی فاز ۲ هم همین کار را خواهد کرد.

### چرا AST و نه درخت تجزیه‌ی کامل (CST)؟

در CST هر قاعده‌ی گرامر یک گره دارد؛ مثلاً `1 + 2` از زنجیره‌ی `expr → assignment → logic_or → ... → additive` می‌گذرد. AST این زنجیره‌های تک‌فرزندی و توکن‌های صرفاً نحوی (`;`، پرانتزها، `:`) را حذف می‌کند و فقط ساختار معنادار را نگه می‌دارد، که برای فازهای بعدی کافی و ساده‌تر است. پرانتزها اطلاعات اضافه‌ای ندارند، چون شکل درخت خودش تقدم را نشان می‌دهد.

## ۳.۲ سلسله‌مراتب گره‌ها

```
Node (kind, loc, type)
├── Program            decls[]
├── Decl (name, nameLoc)
│   ├── VarDecl        declType, init?, isGlobal
│   └── FuncDecl       returnType, params[], body?   (body == null → prototype)
├── Param              name, declType
├── TypeSpec           typeKind ∈ {integer, boolean, char, string, void, array}, arraySize?, element?
├── Stmt
│   ├── Block          stmts[]
│   ├── DeclStmt       decl          (اعلان محلی)
│   ├── ExprStmt       expr
│   ├── IfStmt         cond, thenStmt, elseStmt?
│   ├── ForStmt        init?, cond?, step?, body
│   ├── PrintStmt      args[]
│   └── ReturnStmt     value?
└── Expr
    ├── Identifier     name                     ← برگ
    ├── IntLiteral     value (int64)            ← برگ
    ├── CharLiteral    value, spelling          ← برگ
    ├── StringLiteral  value, spelling          ← برگ
    ├── BoolLiteral    value                    ← برگ
    ├── BinaryExpr     op, left, right          + - * / % ^ < <= > >= == != && ||
    ├── UnaryExpr      op, operand              - !
    ├── PostfixExpr    op, operand              ++ --
    ├── AssignExpr     target, value
    ├── IndexExpr      array, index
    ├── CallExpr       callee, args[]
    └── InitList       elements[]               { ... } در مقداردهی اولیه
```

## ۳.۳ خروجی متنی

`bminor --ast` درخت را با قالب مثال صورت پروژه چاپ می‌کند. برای `return n * factorial(n - 1);` در خط ۳:

```
ReturnStmt(loc=3:5)
  value: BinaryExpr(op='*', loc=3:12)
    left: Identifier(name='n', loc=3:12)
    right: CallExpr(callee='factorial', loc=3:16)
      args[0]: BinaryExpr(op='-', loc=3:26)
        left: Identifier(name='n', loc=3:26)
        right: IntLiteral(value=1, loc=3:30)
```

این خروجی دقیقاً در تست `parser_ast_dump_matches_spec_example` بررسی می‌شود.

`bminor --ast-dot ast.dot` همان درخت را با فرمت Graphviz ذخیره می‌کند (`dot -Tsvg ast.dot -o ast.svg`).

پیاده‌سازی printer دو مرحله دارد: ابتدا AST به یک درخت عمومی (`TreeView`: برچسب + فرزندان برچسب‌دار) تبدیل می‌شود و سپس هر دو قالب خروجی از همین درخت ساخته می‌شوند. به این ترتیب اگر نوع گره‌ی جدیدی اضافه شود، کافی است فقط یک بار توصیف شود.

## ۳.۴ AST در حضور خطا

Parser همیشه یک `Program` برمی‌گرداند. دستورها یا اعلان‌هایی که قابل تحلیل نبوده‌اند حذف می‌شوند و بقیه‌ی برنامه سالم در درخت می‌ماند. برای مثال، اگر پارامتر یک تابع خراب باشد، خود تابع و بدنه‌اش حفظ می‌شود و فقط آن پارامتر حذف می‌شود. لیترال‌هایی که تحلیلگر لغوی معیوب علامت زده (مثل رشته‌ی بسته‌نشده) به‌عنوان برگ در درخت می‌آیند. به همین دلیل Highlighter می‌تواند روی برنامه‌ی دارای خطا هم رنگ‌آمیزی مبتنی بر AST انجام دهد.
