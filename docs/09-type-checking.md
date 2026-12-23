

\# Type Checking



\## ۱. هدف



Type Checking وظیفه بررسی سازگاری نوع داده‌ها در اعلان‌ها، عبارت‌ها، انتساب‌ها، فراخوانی توابع و دستورات کنترلی را بر عهده دارد.



این مرحله پس از Name Resolution انجام می‌شود.



\## ۲. فایل‌های پیاده‌سازی



\- src/semantic/semantic\_type.hpp

\- src/semantic/type\_checker.hpp

\- src/semantic/type\_checker.cpp

\- src/semantic/resolver.hpp



\## ۳. انواع داده



| Type | Description |

|---|---|

| integer | عدد صحیح |

| boolean | مقدار منطقی |

| char | کاراکتر |

| string | رشته |

| void | بدون مقدار بازگشتی |

| array | آرایه |

| function | نوع تابع |

| Error | نوع داخلی برای مدیریت خطا |



نوع آرایه شامل اطلاعات نوع عناصر و اندازه آن است.



نوع تابع شامل نوع بازگشتی و انواع پارامترها است.



\## ۴. ساختار Type Checker



کلاس TypeChecker از الگوی Visitor برای پیمایش AST استفاده می‌کند.



| Method | Description |

|---|---|

| check | بررسی گره و استخراج نوع |

| compatible | بررسی سازگاری دو نوع |

| require | بررسی نوع مورد انتظار |

| lvalue | بررسی قابلیت انتساب |

| initializer | بررسی مقدار اولیه |

| error | ثبت خطای معنایی |



\## ۵. الگوریتم کلی



```text

TypeCheck(program):



&#x20;   Visit declarations



&#x20;   Visit expressions



&#x20;   Determine expression types



&#x20;   Check operand compatibility



&#x20;   Check assignments



&#x20;   Check function calls



&#x20;   Check return statements



&#x20;   Check control conditions



&#x20;   Report semantic errors

```



اطلاعات نوع حاصل از Name Resolution در بررسی عبارت‌ها استفاده می‌شود.



\## ۶. عملگرهای حسابی



عملگرهای حسابی به عملوندهای integer نیاز دارند.



نمونه صحیح:



```c

main: function integer () = {

&#x20;   return 10 + 2 \* 3;

}

```



نمونه نادرست:



```c

main: function integer () = {

&#x20;   return 10 + true;

}

```



Expected diagnostic:



```text

invalid operands for +: integer, boolean

```



\## ۷. عملگرهای منطقی



عملگرهای منطقی به عملوندهای boolean نیاز دارند.



نمونه نادرست:



```c

main: function boolean () = {

&#x20;   return true \&\& 10;

}

```



Expected diagnostic:



```text

invalid operands for \&\&: boolean, integer

```



\## ۸. بررسی انتساب



نوع مقدار سمت راست باید با نوع مقصد انتساب سازگار باشد.



```c

main: function integer () = {

&#x20;   x: integer = 10;

&#x20;   x = true;

&#x20;   return x;

}

```



Expected diagnostic:



```text

assignment type mismatch: integer and boolean

```



\## ۹. بررسی مقدار بازگشتی



نوع مقدار بازگشتی باید با نوع بازگشتی تعریف‌شده برای تابع سازگار باشد.



```c

main: function integer () = {

&#x20;   return true;

}

```



Expected diagnostic:



```text

return type mismatch: expected integer

```



\## ۱۰. بررسی فراخوانی توابع



در فراخوانی تابع موارد زیر بررسی می‌شوند:



\- قابلیت فراخوانی شناسه

\- تعداد آرگومان‌ها

\- سازگاری نوع آرگومان‌ها با پارامترها



نمونه:



```c

f: function integer (x: integer) = {

&#x20;   return x;

}



main: function integer () = {

&#x20;   return f(true);

}

```



Expected diagnostic:



```text

argument type mismatch

```



در صورت ارسال تعداد نادرست آرگومان‌ها:



```text

wrong number of arguments

```



\## ۱۱. بررسی دستورات کنترلی



شرط دستورات if و for باید از نوع boolean باشد.



```c

main: function integer () = {

&#x20;   if (10) {

&#x20;       return 1;

&#x20;   }



&#x20;   return 0;

}

```



Expected diagnostic:



```text

expected boolean, got integer

```



\## ۱۲. بررسی آرایه‌ها



بررسی‌های فعلی آرایه شامل موارد زیر است:



\- نوع اندیس

\- نوع عناصر مقدار اولیه

\- سازگاری نوع آرایه

\- بررسی محدوده برخی اندیس‌های ثابت



\### اندیس نامعتبر



```c

main: function integer () = {

&#x20;   a: array \[3] integer = {1, 2, 3};

&#x20;   return a\[true];

}

```



Expected diagnostic:



```text

expected integer, got boolean

```



\### خروج از محدوده آرایه



```c

main: function integer () = {

&#x20;   a: array \[3] integer = {1, 2, 3};

&#x20;   return a\[5];

}

```



Expected diagnostic:



```text

array index out of bounds

```



\### مقدار اولیه ناسازگار



```c

main: function integer () = {

&#x20;   a: array \[3] integer = {1, true, 3};

&#x20;   return 0;

}

```



Expected diagnostic:



```text

initializer type mismatch: expected integer, got boolean

```



\## ۱۳. مدیریت خطا



خطاهای نوع داده از طریق DiagnosticEngine ثبت می‌شوند.



تحلیلگر تلاش می‌کند پس از شناسایی خطا، بررسی سایر بخش‌های برنامه را ادامه دهد.



نوع داخلی Error برای مدیریت عبارت‌های نامعتبر و کاهش خطاهای آبشاری استفاده می‌شود.



\## ۱۴. تست‌های خودکار



فایل:



tests/test\_type\_checker.cpp



تست‌ها:



1\. type\_checker\_valid\_arithmetic

2\. type\_checker\_assignment\_mismatch

3\. type\_checker\_invalid\_arithmetic

4\. type\_checker\_invalid\_logical\_operands

5\. type\_checker\_return\_mismatch

6\. type\_checker\_argument\_type\_mismatch

7\. type\_checker\_argument\_count\_mismatch

8\. type\_checker\_if\_condition

9\. type\_checker\_for\_condition

10\. type\_checker\_array\_index\_type

11\. type\_checker\_array\_bounds

12\. type\_checker\_array\_initializer

13\. type\_checker\_valid\_function\_call



هر ۱۳ تست در اجرای مجموعه تست‌های فعلی موفق بوده‌اند.



\## ۱۵. محدودیت‌های فعلی



\- تحلیل کامل مسیرهای بازگشت توابع انجام نشده است.

\- بررسی محدوده آرایه‌ها برای تمام عبارت‌های ثابت انجام نمی‌شود.

\- تمام حالت‌های مرزی مربوط به انواع داده و اعلان‌ها هنوز اعتبارسنجی نشده‌اند.

\- موفقیت تست‌های موجود به معنای پوشش کامل تمام قواعد معنایی زبان نیست.



