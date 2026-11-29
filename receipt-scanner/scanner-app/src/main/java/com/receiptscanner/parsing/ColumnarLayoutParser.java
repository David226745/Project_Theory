package com.receiptscanner.parsing;

import com.receiptscanner.currency.CurrencyDetector;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.LineItem;

import java.util.List;
import java.util.Optional;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Layout B, the tabular invoice-style receipt: a labelled store line
 * ({@code Store: Spinneys}) and a table with a header such as
 * {@code QTY  ITEM  PRICE  AMOUNT}, where each row starts with the quantity:
 * {@code 2  Arabic Bread  45,000  90,000}.
 */
public class ColumnarLayoutParser extends AbstractRegexReceiptParser {

    private static final Pattern ROW = Pattern.compile(
            "^(?<qty>\\d{1,3})\\s+(?<name>\\p{L}.*?)\\s+" + CUR + "(?<price>" + AMT + ")\\s+"
                    + CUR + "(?<total>" + AMT + ")\\s*$");
    private static final Pattern STORE_LABEL = Pattern.compile(
            "(?i)^(?:store|merchant|shop|magasin|vendor)\\s*[:#-]\\s*(?<store>.+)$");
    private static final Pattern HEADER = Pattern.compile(
            "(?im)^\\s*(?:qty|qte|quantity)\\b.*\\b(?:item|description|article|product)\\b.*$");
    private static final int HEADER_BONUS = 3;

    /**
     * Creates the parser.
     *
     * @param detector        currency detector
     * @param defaultCurrency fallback currency
     */
    public ColumnarLayoutParser(CurrencyDetector detector, CurrencyCode defaultCurrency) {
        super(detector, defaultCurrency);
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Columnar (QTY | ITEM | PRICE | AMOUNT)";
    }

    /** {@inheritDoc} */
    @Override
    protected int layoutBonus(String text) {
        return HEADER.matcher(text).find() ? HEADER_BONUS : 0;
    }

    /** {@inheritDoc} */
    @Override
    protected String extractStoreName(List<String> lines) {
        for (String line : lines) {
            Matcher m = STORE_LABEL.matcher(line);
            if (m.matches()) {
                return m.group("store").strip();
            }
        }
        return firstTitleLine(lines);
    }

    /** {@inheritDoc} */
    @Override
    protected Optional<LineItem> parseItemLine(String line) {
        Matcher m = ROW.matcher(line);
        return m.matches() ? itemFromGroups(m) : Optional.empty();
    }
}
