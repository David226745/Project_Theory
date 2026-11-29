package com.receiptscanner.parsing;

import com.receiptscanner.currency.CurrencyDetector;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.LineItem;

import java.util.List;
import java.util.Optional;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Layout A, the typical supermarket till receipt: store name on the first
 * line, then lines like {@code Whole Milk 1L   2 x 1.15   2.30} (name,
 * quantity "x" unit price, line total) or {@code Bread   2.50} (quantity 1).
 */
public class ItemizedLayoutParser extends AbstractRegexReceiptParser {

    private static final Pattern QTY_LINE = Pattern.compile(
            "^(?<name>\\p{L}.*?)\\s+(?<qty>\\d{1,3})\\s*[xX×*@]\\s*" + CUR + "(?<price>" + AMT + ")"
                    + "(?:\\s+" + CUR + "(?<total>" + AMT + "))?\\s*$");
    private static final Pattern SINGLE_LINE = Pattern.compile(
            "^(?<name>\\p{L}.*?)\\s+" + CUR + "(?<price>" + AMT + ")\\s*$");

    /**
     * Creates the parser.
     *
     * @param detector        currency detector
     * @param defaultCurrency fallback currency
     */
    public ItemizedLayoutParser(CurrencyDetector detector, CurrencyCode defaultCurrency) {
        super(detector, defaultCurrency);
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Itemized (name  qty x price  total)";
    }

    /** {@inheritDoc} */
    @Override
    protected String extractStoreName(List<String> lines) {
        return firstTitleLine(lines);
    }

    /** {@inheritDoc} */
    @Override
    protected Optional<LineItem> parseItemLine(String line) {
        Matcher m = QTY_LINE.matcher(line);
        if (m.matches()) {
            return itemFromGroups(m);
        }
        m = SINGLE_LINE.matcher(line);
        return m.matches() ? itemFromGroups(m) : Optional.empty();
    }
}
