

\# Code Completion



\## ۱. هدف



موتور تکمیل خودکار کد با استفاده از اطلاعات جدول نمادها و زمینه فعلی کد، پیشنهادهایی متناسب با موقعیت مکان‌نما ارائه می‌دهد.



\## ۲. فایل‌های پیاده‌سازی



\- src/intellisense/completion.hpp

\- src/intellisense/completion.cpp

\- src/semantic/symbol\_table.hpp

\- src/semantic/semantic\_type.hpp



\## ۳. ساختار پیشنهادها



هر پیشنهاد با ساختار CompletionItem نمایش داده می‌شود.



| Field | Description |

|---|---|

| name | نام شناسه یا نوع پیشنهادی |

| kind | دسته پیشنهاد |

| type | اطلاعات نوع |

| score | امتیاز اولویت پیشنهاد |



\## ۴. زمینه تکمیل خودکار



ساختار CompletionContext اطلاعات زمینه‌ای لازم را نگهداری می‌کند.



| Field | Description |

|---|---|

| prefix | پیشوند واردشده توسط کاربر |

| expected | نوع داده مورد انتظار |

| typePosition | موقعیت پیشنهاد نوع داده |
| inComment | قرار داشتن مکان‌نما داخل Comment |
| inString | قرار داشتن مکان‌نما داخل String یا Character Literal |
| functionTypeAllowed | مجاز بودن پیشنهاد `function` بلافاصله پس از دونقطه اعلان |



\## ۵. توابع اصلی



\### completionContext



زمینه تکمیل خودکار را بر اساس متن ورودی و محدوده مشخص می‌کند.



\### complete



با دریافت محدوده، زمینه تکمیل خودکار و موقعیت مکان‌نما، فهرست پیشنهادها را تولید می‌کند.



\## ۶. الگوریتم کلی



```text

CodeCompletion:



&#x20;   Determine completion context



&#x20;   Collect visible symbols



&#x20;   Filter candidates by prefix



&#x20;   Consider expected data type



&#x20;   Rank candidates



&#x20;   Return completion items

```



در موقعیت‌های مربوط به اعلان نوع، پیشنهاد انواع داده متناسب با گرامر ارائه می‌شود. پیشنهاد `function` فقط بلافاصله پس از دونقطه اعلان مجاز است؛ در محل نوع بازگشتی تابع یا نوع عنصر آرایه پیشنهاد نمی‌شود.

پیش از استخراج پیشوند، متن تا محل مکان‌نما از نظر حالت لغوی بررسی می‌شود. اگر مکان‌نما داخل Comment خطی، Comment بلوکی، String یا Character Literal باشد، پیشنهادها خالی هستند. حالت‌های دارای escape مانند `\"` نیز در تشخیص String لحاظ می‌شوند. پس از پایان Comment خطی و ورود به خط بعد، تکمیل خودکار دوباره فعال می‌شود.

برای آرگومان‌های فراخوانی تابع، امضای تابع و شماره آرگومان جاری بررسی می‌شود تا نوع مورد انتظار در رتبه‌بندی پیشنهادها اثر بگذارد.



\## ۷. فیلتر بر اساس پیشوند



اگر کاربر بخشی از نام شناسه را وارد کند، پیشنهادها بر اساس پیشوند فیلتر می‌شوند.



```c

apple: integer = 1;

banana: integer = 2;



main: function integer () = {

&#x20;   return app

```



Expected suggestion:



```text

apple

```



شناسه banana با پیشوند واردشده مطابقت ندارد.



\## ۸. پیشنهاد بر اساس محدوده



موتور تکمیل خودکار از اطلاعات محدوده فعلی و محدوده‌های والد استفاده می‌کند.



```c

main: function integer () = {

&#x20;   outer: integer = 1;



&#x20;   {

&#x20;       inner: integer = 2;

&#x20;   }



&#x20;   return

```



در موقعیت پس از بلوک داخلی، outer قابل پیشنهاد است، اما inner خارج از محدوده دسترسی قرار دارد.



\## ۹. اولویت‌بندی بر اساس نوع مورد انتظار



در موقعیت‌هایی که نوع داده مورد انتظار قابل تشخیص باشد، شناسه‌های دارای نوع سازگار اولویت بیشتری دریافت می‌کنند.



```c

f: function integer (x: integer) = {

&#x20;   return x;

}



main: function integer () = {

&#x20;   number: integer = 10;

&#x20;   flag: boolean = true;



&#x20;   return f(

```



در این نمونه، number به دلیل سازگاری با نوع پارامتر تابع، نسبت به flag اولویت بیشتری دارد.



\## ۱۰. پیشنهاد انواع داده



در موقعیت‌های مربوط به اعلان نوع، انواع داده پیشنهاد می‌شوند.



نمونه:



```c

main: function integer () = {

&#x20;   x:

```



نمونه پیشنهادها:



\- integer

\- boolean

\- char

\- string

\- array



\## ۱۱. موقعیت مکان‌نما



موقعیت مکان‌نما به صورت Byte Offset دریافت می‌شود.



شماره‌گذاری از صفر آغاز می‌شود.



رابط خط فرمان:



```bash

./build-phase2/bminor.exe --complete 20 examples/factorial.bminor

```



برای بررسی کد ناقص از طریق ورودی استاندارد:



```bash

code='main: function integer () = { x: '

printf '%s' "$code" | ./build-phase2/bminor.exe --complete "${#code}" -

```



\## ۱۲. مدیریت کد ناقص



موتور تکمیل خودکار می‌تواند در نمونه‌هایی از کد ناقص نیز پیشنهاد تولید کند.



وجود خطای نحوی لزوماً مانع ارائه پیشنهاد نمی‌شود.



بازیابی خطای Parser امکان استفاده از بخش‌های قابل تحلیل AST را فراهم می‌کند.



\## ۱۳. تست‌های خودکار



فایل:



tests/test\_completion.cpp و tests/test\_hover.cpp



تست‌ها:



1\. completion\_visible\_symbols

2\. completion\_prefix\_filter

3\. completion\_parent\_scope

4\. completion\_hidden\_scope

5\. completion\_expected\_type\_ranking

6\. completion\_type\_suggestions

7\. completion\_context\_prefix



تست‌های جدید شامل حالت‌های مرزی Comment، String، escape، پایان Comment، پیشنهاد نوع در موقعیت‌های مختلف، نوع آرگومان تابع و محدوده Offset مربوط به Hover هستند. تمام ۱۵ تست تکمیل خودکار و ۴ تست Hover در اجرای مجموعه فعلی موفق بوده‌اند.



\## ۱۴. محدودیت‌های فعلی



\- تشخیص زمینه تکمیل خودکار مبتنی بر قواعد فعلی پیاده‌سازی است.

\- نوع مورد انتظار در تمام موقعیت‌های نحوی تشخیص داده نمی‌شود.

\- پیشنهاد انواع داده در همه موقعیت‌ها به طور کامل محدود نشده است.

\- پشتیبانی از کد ناقص به قابلیت بازیابی خطای Parser وابسته است.

\- رابط فعلی از طریق CLI ارائه می‌شود.

\- اتصال مستقیم به محیط‌های ویرایش کد از طریق LSP پیاده‌سازی نشده است.



