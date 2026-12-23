

\# Symbol Table and Scope



\## ۱. هدف



جدول نمادها وظیفه نگهداری اطلاعات شناسه‌ها و فراهم کردن امکان دسترسی به آن‌ها در مراحل تحلیل معنایی و تکمیل خودکار کد را بر عهده دارد.



\## ۲. فایل‌های پیاده‌سازی



\- src/semantic/symbol\_table.hpp

\- src/semantic/semantic\_type.hpp

\- src/semantic/resolver.hpp

\- src/semantic/resolver.cpp



\## ۳. ساختار نماد



هر نماد با ساختار Symbol نمایش داده می‌شود.



| Field | Description |

|---|---|

| name | نام شناسه |

| kind | دسته نماد |

| type | نوع داده |

| scope | محدوده تعریف |

| definition\_loc | موقعیت تعریف |

| references | موقعیت ارجاعات |

| signature | امضای تابع |

| is\_initialized | وضعیت مقداردهی اولیه |

| is\_used | وضعیت استفاده |

| defined | وضعیت تعریف |



\## ۴. انواع نماد



\- Variable

\- Function

\- Parameter



\## ۵. ساختار محدوده‌ها



محدوده‌ها به صورت درختی و سلسله‌مراتبی سازمان‌دهی می‌شوند.



```text

Global Scope

|

|-- Function Scope: main

|   |

|   |-- Block Scope A

|   |

|   |-- Block Scope B

|

|-- Function Scope: sum

```



هر محدوده دارای اشاره‌گر به والد، مجموعه نمادهای محلی و فهرست محدوده‌های فرزند است.



\## ۶. عملیات اصلی



| Method | Description |

|---|---|

| local | جست‌وجو در محدوده فعلی |

| lookup | جست‌وجو در محدوده فعلی و والدها |

| insert | ثبت نماد |

| child | ایجاد محدوده فرزند |

| visible | دریافت نمادهای قابل دسترسی |

| global | دسترسی به محدوده سراسری |



\## ۷. الگوریتم جست‌وجوی شناسه



```text

Lookup(name, scope):



&#x20;   Search name in current scope



&#x20;   If found:

&#x20;       Return symbol



&#x20;   If parent exists:

&#x20;       Search parent scope



&#x20;   Otherwise:

&#x20;       Return null

```



جست‌وجو از نزدیک‌ترین محدوده آغاز می‌شود و در صورت پیدا نشدن شناسه به محدوده والد انتقال می‌یابد.



\## ۸. Shadowing



تعریف شناسه‌ای با نام مشابه یک شناسه در محدوده والد مجاز است، اما Resolver برای آن هشدار صادر می‌کند.



```c

x: integer = 1;



main: function integer () = {

&#x20;   x: integer = 2;

&#x20;   return x;

}

```



Expected diagnostic:



```text

declaration shadows: x

```



\## ۹. تعریف تکراری



تعریف تکراری یا ناسازگار در یک محدوده توسط Resolver گزارش می‌شود.



```c

x: integer = 1;

x: integer = 2;

```



Expected diagnostic:



```text

duplicate or conflicting declaration: x

```



\## ۱۰. جداسازی محدوده‌ها



شناسه‌های تعریف‌شده در یک بلوک داخلی، خارج از آن بلوک قابل دسترسی نیستند.



```c

main: function integer () = {

&#x20;   {

&#x20;       x: integer = 1;

&#x20;   }



&#x20;   return x;

}

```



Expected diagnostic:



```text

undefined identifier: x

```



\## ۱۱. پیچیدگی زمانی



جدول نمادهای هر محدوده با unordered\_map پیاده‌سازی شده است.



\- جست‌وجوی محلی: به طور متوسط O(1)

\- درج نماد: به طور متوسط O(1)

\- جست‌وجوی سلسله‌مراتبی: به طور متوسط O(d)



در اینجا d عمق سلسله‌مراتب محدوده‌ها است.



\## ۱۲. تست‌های خودکار



فایل:



tests/test\_symbol\_table.cpp



تست‌ها:



1\. symbol\_table\_global\_lookup

2\. symbol\_table\_parent\_lookup

3\. symbol\_table\_nested\_scope

4\. symbol\_table\_shadowing

5\. symbol\_table\_sibling\_isolation



هر پنج تست در اجرای مجموعه تست‌های فعلی موفق بوده‌اند.



\## ۱۳. وابستگی به سایر بخش‌ها



Symbol Table توسط بخش‌های زیر استفاده می‌شود:



\- Name Resolution

\- Type Checking از طریق اطلاعات نوع ثبت‌شده در AST

\- Code Completion

\- Semantic Diagnostics



این ساختار امکان اشتراک اطلاعات معنایی میان بخش‌های مختلف Front-End را فراهم می‌کند.



