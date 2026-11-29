package com.receiptscanner.parsing;

import com.receiptscanner.currency.CurrencyDetector;
import com.receiptscanner.exception.ReceiptParseException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;
import com.receiptscanner.util.AmountParser;

import java.math.BigDecimal;
import java.time.DateTimeException;
import java.time.LocalDate;
import java.util.List;
import java.util.Optional;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Template-method base for regex parsers. Handles everything common to all
 * layouts (date, VAT, total, currency) and leaves the layout-specific parts,
 * store name and item lines, to subclasses.
 */
public abstract class AbstractRegexReceiptParser implements ReceiptParser {

    /** Regex for one amount, for use inside item patterns. */
    protected static final String AMT = AmountParser.AMOUNT.pattern();
    /** Optional currency marker in front of an amount. */
    protected static final String CUR = "(?:[$€£¥]|L\\.L\\.|LBP|USD|EUR)?\\s?";

    private static final Pattern ISO_DATE = Pattern.compile("\\b(\\d{4})-(\\d{1,2})-(\\d{1,2})\\b");
    private static final Pattern DMY_DATE = Pattern.compile("\\b(\\d{1,2})[/.\\-](\\d{1,2})[/.\\-](\\d{4}|\\d{2})\\b");
    private static final Pattern TOTAL_LINE = Pattern.compile("(?i)^(?:grand\\s+)?total\\b.*");
    private static final Pattern SUBTOTAL_LINE = Pattern.compile("(?i)^sub\\s*-?\\s*total\\b.*");
    private static final Pattern VAT_LINE = Pattern.compile("(?i)^(?:vat|tva|tax)\\b.*");
    private static final Pattern SUMMARY_LINE = Pattern.compile(
            "(?i).*\\b(sub\\s*-?\\s*total|subtotal|total|vat|tva|tax|change|cash|card|paid|balance|tel|phone|date|time|discount|tip|thank)\\b.*");

    private final CurrencyDetector currencyDetector;
    private final CurrencyCode defaultCurrency;

    /**
     * Creates the parser.
     *
     * @param currencyDetector detector used to find the receipt currency
     * @param defaultCurrency  currency assumed when none is detected
     */
    protected AbstractRegexReceiptParser(CurrencyDetector currencyDetector, CurrencyCode defaultCurrency) {
        this.currencyDetector = currencyDetector;
        this.defaultCurrency = defaultCurrency;
    }

    /** {@inheritDoc} */
    @Override
    public final Receipt parse(String text) throws ReceiptParseException {
        if (text == null || text.isBlank()) {
            throw new ReceiptParseException("Receipt text is empty");
        }
        List<String> lines = text.lines().map(String::strip).filter(l -> !l.isEmpty()).toList();

        Receipt receipt = new Receipt();
        receipt.setRawText(text);
        receipt.setStoreName(extractStoreName(lines));
        receipt.setPurchaseDate(extractDate(text).orElse(null));
        receipt.setCurrency(currencyDetector.detect(text).orElse(defaultCurrency));

        for (String line : lines) {
            if (!isSummaryLine(line)) {
                parseItemLine(line).ifPresent(receipt::addItem);
            }
        }

        BigDecimal vat = findAmount(lines, VAT_LINE).orElse(BigDecimal.ZERO);
        receipt.setVat(vat);
        BigDecimal subtotal = findAmount(lines, SUBTOTAL_LINE).orElse(receipt.getItemsSubtotal());
        receipt.setTotal(findAmount(lines, TOTAL_LINE).orElse(subtotal.add(vat)));
        return receipt;
    }

    /** {@inheritDoc} */
    @Override
    public int matchScore(String text) {
        if (text == null) {
            return 0;
        }
        int items = (int) text.lines().map(String::strip)
                .filter(l -> !l.isEmpty() && !isSummaryLine(l))
                .filter(l -> parseItemLine(l).isPresent())
                .count();
        return items == 0 ? 0 : items + layoutBonus(text);
    }

    /**
     * Extra score for layout-specific markers (e.g. a column header).
     *
     * @param text OCR text
     * @return bonus points, 0 by default
     */
    protected int layoutBonus(String text) {
        return 0;
    }

    /**
     * Finds the store name.
     *
     * @param lines non-blank, stripped lines
     * @return store name, or {@code null} if not found
     */
    protected abstract String extractStoreName(List<String> lines);

    /**
     * Tries to read one item line.
     *
     * @param line a stripped, non-summary line
     * @return the item, or empty if the line is not an item
     */
    protected abstract Optional<LineItem> parseItemLine(String line);

    /**
     * Returns the first line that looks like a store name: has at least three
     * letters and is not a summary or separator line.
     *
     * @param lines candidate lines
     * @return the store name, or {@code null}
     */
    protected String firstTitleLine(List<String> lines) {
        return lines.stream()
                .filter(l -> l.chars().filter(Character::isLetter).count() >= 3)
                .filter(l -> !isSummaryLine(l))
                .findFirst()
                .orElse(null);
    }

    /**
     * Builds an item from regex groups named {@code name}, {@code qty} and
     * {@code price}. A missing qty group means quantity 1.
     *
     * @param m a successful matcher
     * @return the item, or empty if the numbers are invalid
     */
    protected Optional<LineItem> itemFromGroups(Matcher m) {
        String qtyText = groupOrNull(m, "qty");
        int qty;
        try {
            qty = qtyText == null ? 1 : Integer.parseInt(qtyText);
        } catch (NumberFormatException e) {
            return Optional.empty();
        }
        Optional<BigDecimal> price = AmountParser.parse(m.group("price"));
        if (qty <= 0 || price.isEmpty()) {
            return Optional.empty();
        }
        return Optional.of(new LineItem(m.group("name").strip(), qty, price.get()));
    }

    private static String groupOrNull(Matcher m, String name) {
        try {
            return m.group(name);
        } catch (IllegalArgumentException e) {
            return null;
        }
    }

    /**
     * Tells whether a line is a total/VAT/payment/header line rather than an item.
     *
     * @param line the line
     * @return {@code true} if it should not be parsed as an item
     */
    protected boolean isSummaryLine(String line) {
        return SUMMARY_LINE.matcher(line).matches();
    }

    /**
     * Extracts the first valid date in the text (yyyy-MM-dd, dd/MM/yyyy,
     * dd-MM-yy...). If the middle number is above 12 the date is read as US
     * month/day/year.
     *
     * @param text OCR text
     * @return the date, if any
     */
    protected Optional<LocalDate> extractDate(String text) {
        Matcher iso = ISO_DATE.matcher(text);
        while (iso.find()) {
            Optional<LocalDate> d = safeDate(Integer.parseInt(iso.group(1)),
                    Integer.parseInt(iso.group(2)), Integer.parseInt(iso.group(3)));
            if (d.isPresent()) {
                return d;
            }
        }
        Matcher dmy = DMY_DATE.matcher(text);
        while (dmy.find()) {
            int a = Integer.parseInt(dmy.group(1));
            int b = Integer.parseInt(dmy.group(2));
            int year = Integer.parseInt(dmy.group(3));
            if (year < 100) {
                year += 2000;
            }
            Optional<LocalDate> d = b > 12 ? safeDate(year, a, b) : safeDate(year, b, a);
            if (d.isPresent()) {
                return d;
            }
        }
        return Optional.empty();
    }

    private static Optional<LocalDate> safeDate(int y, int m, int d) {
        try {
            return Optional.of(LocalDate.of(y, m, d));
        } catch (DateTimeException e) {
            return Optional.empty();
        }
    }

    /**
     * Finds the last amount on the first line matching {@code linePattern},
     * ignoring percentages such as "11%".
     *
     * @param lines       receipt lines
     * @param linePattern pattern selecting the line
     * @return the amount, if found
     */
    protected Optional<BigDecimal> findAmount(List<String> lines, Pattern linePattern) {
        for (String line : lines) {
            if (linePattern.matcher(line).matches()) {
                Optional<BigDecimal> amount = lastAmount(line);
                if (amount.isPresent()) {
                    return amount;
                }
            }
        }
        return Optional.empty();
    }

    private static Optional<BigDecimal> lastAmount(String line) {
        Matcher m = AmountParser.AMOUNT.matcher(line);
        String last = null;
        while (m.find()) {
            boolean isPercent = m.end() < line.length() && line.charAt(m.end()) == '%';
            if (!isPercent) {
                last = m.group();
            }
        }
        return AmountParser.parse(last);
    }
}
