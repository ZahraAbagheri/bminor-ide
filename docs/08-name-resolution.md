# Name Resolution

## ۱. هدف

Name Resolution وظیفه شناسایی اعلان متناظر با هر شناسه در برنامه را بر عهده دارد. این مرحله پس از ساخت AST و پیش از Type Checking انجام می‌شود.

## ۲. فایل‌های پیاده‌سازی

- `src/semantic/resolver.hpp`
- `src/semantic/resolver.cpp`
- `src/semantic/symbol_table.hpp`

## ۳. ساختار Resolver

کلاس Resolver از الگوی Visitor برای پیمایش AST استفاده می‌کند.

| Component | Description |
|---|---|
| table | جدول نمادها |
| current | محدوده فعلی |
| globalPass | وضعیت مرحله ثبت اعلان‌های سراسری |
| bindings | ارتباط گره‌های AST با نمادها |
| scopes | ارتباط گره‌های AST با محدوده‌ها |
| diag | سامانه گزارش خطا |

## ۴. الگوریتم Two-Pass

### Pass 1: Declaration Collection

در مرحله اول، اعلان‌های سراسری ثبت می‌شوند:

- ثبت متغیرهای سراسری
- ثبت نام توابع
- استخراج نوع داده‌ها
- استخراج امضای توابع
- بررسی اعلان‌های تکراری یا ناسازگار

### Pass 2: Name Resolution

در مرحله دوم، بدنه توابع و سایر گره‌های AST بررسی می‌شوند:

- ایجاد محدوده توابع
- ثبت پارامترها
- ایجاد محدوده بلوک‌ها
- ثبت متغیرهای محلی
- جست‌وجوی شناسه‌ها
- کنترل ترتیب اعلان‌های سراسری
- اتصال شناسه‌ها به نمادها
- ثبت موقعیت ارجاعات

## ۵. Forward Reference

فراخوانی تابع پیش از تعریف کامل آن فقط در صورتی مجاز است که Prototype سازگار آن پیش‌تر در فایل آمده باشد. جمع‌آوری اولیه اعلان‌ها به‌تنهایی مجوز استفاده از نامی که هنوز اعلان نشده نیست.

نمونه معتبر:

```c
sum: function integer (x: integer);

main: function integer () = {
    return sum(5);
}

sum: function integer (x: integer) = {
    return x + 1;
}
```

فراخوانی تابع بدون اعلان قبلی و نیز استفاده از متغیر سراسری پیش از اعلان آن، خطای معنایی ایجاد می‌کند.

## ۶. Function Prototype

اعلان اولیه تابع می‌تواند پیش از تعریف کامل آن قرار گیرد. Resolver سازگاری امضای اعلان و تعریف تابع را بررسی می‌کند.

## ۷. Conflicting Declaration

اگر نوع یا امضای دو اعلان سازگار نباشد، خطا گزارش می‌شود.

```c
sum: function integer (x: integer);

sum: function boolean (x: integer) = {
    return true;
}
```
