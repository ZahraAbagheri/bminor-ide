

\# Semantic Diagnostics



\## ۱. هدف



سامانه Diagnostics وظیفه جمع‌آوری، مدیریت و نمایش خطاها، هشدارها و پیام‌های اطلاع‌رسانی حاصل از مراحل مختلف تحلیل کد را بر عهده دارد.



در فاز دوم، گزارش خطاهای معنایی و خروجی ساختاریافته JSON به امکانات فاز اول اضافه شده‌اند.



\## ۲. فایل‌های پیاده‌سازی



\- src/common/diagnostics.hpp

\- src/common/diagnostics.cpp

\- src/semantic/resolver.cpp

\- src/semantic/type\_checker.cpp

\- src/main.cpp



\## ۳. مراحل تولید پیام



| Phase | Description |

|---|---|

| Lexical | تحلیل لغوی |

| Syntax | تحلیل نحوی |

| Semantic | تحلیل معنایی |

| Driver | مدیریت اجرای برنامه |



پیام‌های مراحل مختلف در DiagnosticEngine جمع‌آوری می‌شوند.



\## ۴. سطوح پیام



| Severity | Description |

|---|---|

| Error | خطای برنامه |

| Warning | هشدار درباره مشکل احتمالی |

| Info | پیام اطلاع‌رسانی |

| Note | توضیح تکمیلی |



\## ۵. ساختار پیام



هر پیام شامل اطلاعات مربوط به نوع خطا و موقعیت آن در کد منبع است.



| Field | Description |

|---|---|

| severity | سطح پیام |

| phase | مرحله تحلیل |

| message | متن پیام |

| file | نام فایل |

| line | شماره خط |

| column | شماره ستون |

| length | طول بخش مرتبط با پیام |



\## ۶. خطاهای Name Resolution



خطاهای این بخش شامل موارد زیر هستند:



\- شناسه تعریف‌نشده

\- اعلان تکراری

\- اعلان ناسازگار

\- پارامتر تکراری



نمونه:



```c

main: function integer () = {

&#x20;   return missing;

}

```



Expected diagnostic:



```text

undefined identifier: missing

```



\## ۷. خطاهای Type Checking



خطاهای این بخش شامل موارد زیر هستند:



\- ناسازگاری نوع انتساب

\- ناسازگاری نوع مقدار اولیه

\- عملوند نامعتبر

\- ناسازگاری نوع مقدار بازگشتی

\- نوع یا تعداد نادرست آرگومان‌ها

\- شرط نامعتبر

\- اندیس نامعتبر آرایه

\- خروج اندیس ثابت از محدوده آرایه



\## ۸. هشدار Shadowing



تعریف شناسه‌ای با نام مشابه یک شناسه در محدوده والد باعث تولید هشدار می‌شود.



```c

x: integer = 1;



main: function integer () = {

&#x20;   x: integer = 2;

&#x20;   return x;

}

```



Expected warning:



```text

declaration shadows: x

```



\## ۹. متغیر استفاده‌نشده



متغیرهای محلی که در برنامه خوانده نشده‌اند، می‌توانند پیام اطلاع‌رسانی دریافت کنند.



```c

main: function integer () = {

&#x20;   x: integer = 10;

&#x20;   return 0;

}

```



Expected info:



```text

unused variable: x

```



\## ۱۰. متغیر بدون مقدار اولیه



خواندن متغیر محلی پیش از مقداردهی اولیه باعث تولید هشدار می‌شود.



```c

main: function integer () = {

&#x20;   x: integer;

&#x20;   return x;

}

```



Expected warning:



```text

variable may be uninitialized: x

```



پس از انتساب مستقیم مقدار، وضعیت مقداردهی متغیر به‌روزرسانی می‌شود.



\## ۱۱. خروجی JSON



برای دریافت پیام‌ها در قالب JSON از دستور زیر استفاده می‌شود:



```bash

./build-phase2/bminor.exe --diagnostics-json examples/errors.bminor

```



نمونه ساختار خروجی:



```json

\[

&#x20;   {

&#x20;       "severity": "error",

&#x20;       "phase": "semantic",

&#x20;       "message": "undefined identifier: missing",

&#x20;       "file": "test.bminor",

&#x20;       "line": 2,

&#x20;       "column": 12,

&#x20;       "length": 7

&#x20;   }

]

```



این ساختار امکان پردازش پیام‌ها توسط ابزارهای دیگر را فراهم می‌کند.



\## ۱۲. بازیابی و ادامه تحلیل



سامانه تحلیل تلاش می‌کند پس از شناسایی خطا، بررسی سایر بخش‌های برنامه را ادامه دهد.



خطاهای لغوی، نحوی و معنایی می‌توانند در یک اجرای برنامه گزارش شوند.



نوع داخلی Error نیز برای مدیریت عبارت‌های نامعتبر و کاهش خطاهای آبشاری استفاده می‌شود.



\## ۱۳. تست‌های خودکار



فایل:



tests/test\_diagnostics.cpp



تست‌ها:



1\. diagnostics\_unused\_variable

2\. diagnostics\_uninitialized\_variable

3\. diagnostics\_initialized\_after\_assignment

4\. diagnostics\_shadowing\_severity

5\. diagnostics\_multiple\_semantic\_errors

6\. diagnostics\_semantic\_phase\_and\_location

7\. diagnostics\_valid\_program



هر هفت تست در مجموعه تست‌های فعلی موفق بوده‌اند.



\## ۱۴. محدودیت‌های فعلی



\- تحلیل مقداردهی اولیه مبتنی بر پیمایش AST است.

\- تحلیل کامل جریان کنترل برای شاخه‌ها و حلقه‌ها انجام نمی‌شود.

\- بررسی استفاده‌نشدن نمادها عمدتاً بر متغیرهای محلی متمرکز است.

\- جلوگیری از خطاهای آبشاری در تمام حالت‌های ممکن تضمین نشده است.



\## ۱۵. نتیجه اعتبارسنجی



نتیجه اجرای مجموعه تست‌های واحد فاز اول و دوم:



114/114 tests passed, 0 failed check(s)



نتیجه اجرای CTest:



100% tests passed, 0 tests failed out of 7



