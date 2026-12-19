package com.tireregroover.gluqlo;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.os.Build;

import java.text.DateFormatSymbols;
import java.util.Locale;

/**
 * Localized-date helper for the native clock (src/date_android.cpp).
 *
 * Desktop does two things that Android's C toolchain cannot: it names the weekday and month in
 * the user's language, and it draws scripts the bundled Audiowide/Chakra Petch faces have no
 * glyphs for. This class is the framework equivalent of both halves of src/clock_render.c:
 *
 *   formatLongDate()  replaces strftime("%A, %d %B %Y") plus the glibc LC_TIME locale. Bionic's
 *                     setlocale(LC_TIME, "") always yields "C", so the names have to come from
 *                     java.text, which on Android already delegates to ICU. java.text rather
 *                     than android.icu because minSdk is 21 and android.icu is API 24+.
 *   renderDate()      replaces create_pango_date_layout() and render_pango_layout_surface().
 *                     Paint's default typeface walks the system fallback chain (Roboto, then
 *                     Noto Sans CJK, Noto Sans Tibetan, ...) exactly as Pango asks fontconfig
 *                     for a face that covers the text, so no font has to be shipped or
 *                     registered.
 *
 * Both methods fail soft in the same direction on purpose: a null Bitmap or an empty String
 * makes the native side draw the numeric YYYY / MM / DD date, which is always legible. Nothing
 * here may throw into JNI.
 */
public final class GluqloDate {

    private GluqloDate() {
    }

    /**
     * Desktop's literal "%A, %d %B %Y" with the device locale's words: the translated weekday
     * name, ", ", the zero-padded day of month, " ", the translated month name, " ", and the
     * four-digit year. Word order is deliberately NOT the region's own layout, so a Japanese
     * device prints "火曜日, 16 12月 2026" just as glibc does, rather than what
     * DateFormat.getDateInstance(FULL) would reorder to. That is the whole point of composing
     * the names by hand instead of handing a DateFormat the job.
     *
     * @param wday {@code struct tm.tm_wday}, 0 = Sunday
     * @param mon  {@code struct tm.tm_mon}, 0 = January
     * @param mday {@code struct tm.tm_mday}, 1..31
     * @param year full year, {@code tm_year + 1900}
     * @return the formatted date, or "" if it cannot be produced (never null)
     */
    public static String formatLongDate(int wday, int mon, int mday, int year) {
        try {
            if (mday < 1 || mday > 31 || year < 0) {
                return "";
            }
            DateFormatSymbols symbols = DateFormatSymbols.getInstance(deviceLocale());
            String weekday = weekdayName(symbols, wday);
            String month = monthName(symbols, mon);
            if (weekday == null || weekday.length() == 0 || month == null || month.length() == 0) {
                return "";
            }
            // The digits are padded here rather than with String.format so no locale can turn
            // them into Arabic-Indic numerals: glibc's %d and %Y always print ASCII digits, and
            // matching desktop means matching that too.
            return weekday + ", " + pad(mday, 2) + " " + month + " " + pad(year, 4);
        } catch (Throwable t) {
            // Missing locale data, an unexpected array shape, anything: the empty string sends
            // the native side to the numeric date instead of taking the clock down.
            return "";
        }
    }

    /**
     * Draws {@code text} in bold at {@code textSizePx} into a software ARGB_8888 Bitmap, using
     * the system font stack and its automatic glyph fallback.
     *
     * @param text       the date, decoded into a Java String by the caller
     * @param argb       packed colour, alpha in the top byte, as Paint.setColor() wants
     * @param textSizePx the size the clock asked for, in pixels
     * @param maxWidthPx the widest the date may be; the line is shrunk to fit first
     * @return the bitmap, or null if the native side should use the numeric date
     */
    public static Bitmap renderDate(String text, int argb, float textSizePx, int maxWidthPx) {
        if (text == null || text.length() == 0 || textSizePx <= 0f || maxWidthPx < 1) {
            return null;
        }
        try {
            Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.LINEAR_TEXT_FLAG);
            // create_pango_date_layout() forces PANGO_WEIGHT_BOLD on the family, so the
            // framework path is bold too. Synthetic bold on the default face is the closest
            // match without pinning a family that may not exist.
            paint.setFakeBoldText(true);
            paint.setColor(argb);

            if (!hasEveryGlyph(paint, text)) {
                return null;  // never draw tofu; the numeric date is better than boxes
            }

            // The auto-shrink loop from create_pango_date_layout(): step down by 8% of the
            // current size until the line fits maxWidthPx, and give up below 55% of the size
            // the clock asked for. Sizes under the floor are rejected even if they would fit,
            // so the date never becomes unreadably small.
            float size = textSizePx;
            float minSize = size * 0.55f;
            float width = 0f;
            boolean fits = false;
            while (size >= minSize) {
                paint.setTextSize(size);
                width = paint.measureText(text);
                if (width <= maxWidthPx) {
                    fits = true;
                    break;
                }
                size -= size * 0.08f;
            }
            if (!fits || width < 1f) {
                return null;
            }

            Paint.FontMetrics metrics = new Paint.FontMetrics();
            paint.getFontMetrics(metrics);
            // Scripts like Tibetan, Khmer and Devanagari stack marks past the line metrics, so
            // grow the box to the real ink bounds wherever they are taller than the metrics.
            // measureText() advance is kept for the width: ceil(advance) <= maxWidthPx for an
            // integer maxWidthPx, so the caller's own screen-width check still passes.
            Rect ink = new Rect();
            paint.getTextBounds(text, 0, text.length(), ink);
            float ascent = Math.max(-metrics.top, (float) -ink.top);
            float descent = Math.max(metrics.descent, (float) ink.bottom);

            int w = (int) Math.ceil(width);
            int h = (int) Math.ceil(ascent + descent);
            if (w < 1 || h < 1) {
                return null;
            }

            Bitmap bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            Canvas canvas = new Canvas(bitmap);
            // Baseline pushed down by the full ascent so nothing above it is clipped. A fresh
            // bitmap is fully transparent, so no CLEAR draw is needed.
            canvas.drawText(text, 0f, ascent, paint);
            return bitmap;
        } catch (Throwable t) {
            // Includes OutOfMemoryError on a very wide screen: null makes the native side fall
            // back to the numeric date, which needs no extra allocation.
            return null;
        }
    }

    /**
     * The device's formatting locale. Locale.getDefault(Category.FORMAT) is the correct call --
     * it follows the locale used for numbers and dates rather than for text -- but it only
     * exists from API 24, and gluqlo's minSdk is 21, so older devices get the plain default.
     */
    private static Locale deviceLocale() {
        if (Build.VERSION.SDK_INT >= 24) {
            try {
                return Locale.getDefault(Locale.Category.FORMAT);
            } catch (Throwable ignored) {
                // fall through to the unqualified default
            }
        }
        return Locale.getDefault();
    }

    /**
     * java.text stores weekday names ONE-based: weekdays[0] is an ignored placeholder and
     * Calendar.SUNDAY is 1, while struct tm's tm_wday has Sunday at 0. The eight-entry shape is
     * what Android's ICU-backed DateFormatSymbols returns, but the length is tested rather than
     * assumed so a seven-entry, zero-based array would still be read correctly.
     */
    private static String weekdayName(DateFormatSymbols symbols, int wday) {
        if (wday < 0 || wday > 6) {
            return null;
        }
        String[] weekdays = symbols.getWeekdays();
        if (weekdays == null) {
            return null;
        }
        int index = weekdays.length >= 8 ? wday + 1 : wday;
        return index < weekdays.length ? weekdays[index] : null;
    }

    /**
     * Month names, by contrast, are zero-based (Calendar.JANUARY is 0), which is already tm_mon.
     * The array may carry a thirteenth entry for Calendar.UNDECIMBER; it is never indexed.
     * getMonths() returns the formatting form, the same form glibc's %B gives.
     */
    private static String monthName(DateFormatSymbols symbols, int mon) {
        if (mon < 0 || mon > 11) {
            return null;
        }
        String[] months = symbols.getMonths();
        return months != null && mon < months.length ? months[mon] : null;
    }

    private static String pad(int value, int digits) {
        String text = Integer.toString(value);
        StringBuilder builder = new StringBuilder(digits);
        for (int i = text.length(); i < digits; i++) {
            builder.append('0');
        }
        return builder.append(text).toString();
    }

    /**
     * The Android equivalent of pango_layout_get_unknown_glyphs_count() != 0: hasGlyph() asks
     * the same font stack -- including the system fallbacks -- that drawText() will use, so a
     * false here means some character would have been drawn as a box.
     *
     * Paint.hasGlyph() takes the whole String (there is no codepoint overload in the SDK), which
     * is the same all-or-nothing question the Pango path asks. It is API 23+, so below that the
     * check is skipped rather than crashing on a NoSuchMethodError; a device that old is far
     * more likely to hit the bundled-face fast path anyway, and renderDate()'s catch(Throwable)
     * is the safety net if a ROM disagrees.
     */
    private static boolean hasEveryGlyph(Paint paint, String text) {
        if (Build.VERSION.SDK_INT < 23) {
            return true;
        }
        return paint.hasGlyph(text);
    }
}
