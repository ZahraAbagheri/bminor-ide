

\# Name Resolution



\## ۱. هدف



Name Resolution وظیفه شناسایی اعلان متناظر با هر شناسه در برنامه را بر عهده دارد. این مرحله پس از ساخت AST و پیش از Type Checking انجام می‌شود.



\## ۲. فایل‌های پیاده‌سازی



\- src/semantic/resolver.hpp

\- src/semantic/resolver.cpp

\- src/semantic/symbol\_table.hpp



\## ۳. ساختار Resolver



کلاس Resolver از الگوی Visitor برای پیمایش AST استفاده می‌کند.



اجزای اصلی:



| Component | Description |

|---|---|

| table | جدول نمادها |

| current | محدوده فعلی |

| globalPass | وضعیت مرحله ثبت اعلان‌های سراسری |

| bindings | ارتباط گره‌های AST با نمادها |

| scopes | ارتباط گره‌های AST با محدوده‌ها |

| diag | سامانه گزارش خطا |



\## ۴. الگوریتم Two-Pass



تحلیل شناسه‌ها در دو مرحله انجام می‌شود.



\### Pass 1: Declaration Collection



در مرحله اول، اعلان‌های سراسری ثبت می‌شوند.



\- ثبت متغیرهای سراسری

\- ثبت نام توابع

\- استخراج نوع داده‌ها

\- استخراج امضای توابع

\- بررسی اعلان‌های تکراری یا ناسازگار



\### Pass 2: Name Resolution



در مرحله دوم، بدنه توابع و سایر گره‌های AST بررسی می‌شوند.



\- ایجاد محدوده توابع

\- ثبت پارامترها

\- ایجاد محدوده بلوک‌ها

\- ثبت متغیرهای محلی

\- جست‌وجوی شناسه‌ها

\- اتصال شناسه‌ها به نمادها

\- ثبت موقعیت ارجاعات



\## ۵. شبه‌کد الگوریتم



```

Resolve(program):



&#x20;   current = global scope



&#x20;   globalPass = true



&#x20;   For each declaration:

&#x20;       Register declaration



&#x20;   globalPass = false



&#x20;   For each declaration:

&#x20;       Visit declaration

&#x20;       Resolve identifiers



&#x20;   Report unused local variables

```



\## ۶. Forward Reference



ثبت اولیه توابع امکان فراخوانی تابع پیش از محل تعریف آن را فراهم می‌کند.



```c

main: function integer () = {

&#x20;   return sum(5);

}



sum: function integer (x: integer) = {

&#x20;   return x + 1;

}

```



این نمونه بدون خطای معنایی تحلیل می‌شود.



\## ۷. Function Prototype



اعلان اولیه تابع می‌تواند پیش از تعریف کامل آن قرار گیرد.



```c

sum: function integer (x: integer);



main: function integer () = {

&#x20;   return sum(5);

}



sum: function integer (x: integer) = {

&#x20;   return x + 1;

}

```



Resolver سازگاری امضای اعلان و تعریف تابع را بررسی می‌کند.



\## ۸. Conflicting Declaration



اگر نوع یا امضای دو اعلان سازگار نباشد، خطا گزارش می‌شود.



```c

sum: function integer (x: integer);



sum: function boolean (x: integer) = {

&#x20;   return true;

}

```



Expected diagnostic:



```

duplicate or conflicting declaration: sum

```



\## ۹. Undefined Identifier



در صورت پیدا نشدن شناسه در محدوده فعلی و محدوده‌های والد، خطای معنایی صادر می‌شود.



```c

main: function integer () = {

&#x20;   return unknown;

}

```



Expected diagnostic:



```

undefined identifier: unknown

```



برای جلوگیری از توقف تحلیل، نوع خطا به شناسه اختصاص داده می‌شود.



\## ۱۰. Duplicate Parameter



پارامترهای یک تابع نباید نام تکراری داشته باشند.



```c

f: function integer (x: integer, x: integer) = {

&#x20;   return x;

}

```



Expected diagnostic:



```

duplicate parameter: x

```



\## ۱۱. ثبت ارجاعات



هنگام شناسایی یک شناسه:



1\. نماد متناظر جست‌وجو می‌شود.

2\. ارتباط گره AST با نماد ثبت می‌شود.

3\. نوع نماد به گره AST اختصاص داده می‌شود.

4\. موقعیت ارجاع ذخیره می‌شود.

5\. وضعیت استفاده یا مقداردهی نماد به‌روزرسانی می‌شود.



در انتساب مستقیم به یک متغیر، سمت راست پیش از ثبت مقداردهی سمت چپ بررسی می‌شود.



\## ۱۲. ارتباط با سایر اجزا



خروجی Name Resolution در بخش‌های زیر استفاده می‌شود:



\- Type Checking

\- Code Completion

\- Semantic Diagnostics



اطلاعات نوع ثبت‌شده در AST امکان بررسی سازگاری نوع‌ها را فراهم می‌کند.



\## ۱۳. تست‌های خودکار



فایل:



tests/test\_resolver.cpp



تست‌ها:



1\. resolver\_duplicate\_declaration

2\. resolver\_undefined\_identifier

3\. resolver\_scope\_isolation

4\. resolver\_shadowing\_warning

5\. resolver\_forward\_reference

6\. resolver\_function\_prototype

7\. resolver\_conflicting\_prototype

8\. resolver\_duplicate\_parameter



هر هشت تست در مجموعه تست‌های فعلی موفق بوده‌اند.



\## ۱۴. محدودیت‌های فعلی



\- تحلیل مقداردهی اولیه مبتنی بر ترتیب پیمایش AST است.

\- تحلیل کامل جریان کنترل برای شاخه‌ها و حلقه‌ها انجام نمی‌شود.

\- بررسی استفاده‌نشدن نمادها عمدتاً بر متغیرهای محلی متمرکز است.

\- تمام حالت‌های مرزی مربوط به ترتیب اعلان‌ها هنوز اعتبارسنجی نشده‌اند.



