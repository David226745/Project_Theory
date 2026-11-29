package com.receiptscanner.parsing;

import com.receiptscanner.currency.CurrencyDetector;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.Receipt;
import com.receiptscanner.util.AmountParser;
import org.junit.jupiter.api.Test;

import java.math.BigDecimal;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.LocalDate;
import java.util.List;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;

/**
 * Parses the text fixtures in {@code samples/} end to end.
 */
class ReceiptParsingTest {

    private final CurrencyDetector detector = new CurrencyDetector();
    private final ParserSelector selector = new ParserSelector(List.of(
            new ItemizedLayoutParser(detector, CurrencyCode.USD),
            new ColumnarLayoutParser(detector, CurrencyCode.USD)));

    private Receipt parse(String fixture) throws Exception {
        return selector.parse(Files.readString(Path.of("samples", fixture)));
    }

    @Test
    void parsesItemizedEuroReceipt() throws Exception {
        Receipt r = parse("receipt_carrefour_eur.txt");
        assertEquals("CARREFOUR MARKET", r.getStoreName());
        assertEquals(LocalDate.of(2025, 3, 14), r.getPurchaseDate());
        assertEquals(CurrencyCode.EUR, r.getCurrency());
        assertEquals(4, r.getItems().size());
        assertEquals(2, r.getItems().get(0).getQuantity());
        assertEquals(0, new BigDecimal("0.76").compareTo(r.getVat()));
        assertEquals(0, new BigDecimal("14.50").compareTo(r.getTotal()));
    }

    @Test
    void parsesItemizedDollarReceipt() throws Exception {
        Receipt r = parse("receipt_walmart_usd.txt");
        assertEquals(CurrencyCode.USD, r.getCurrency());
        assertEquals(5, r.getItems().size());
        assertEquals(0, new BigDecimal("34.87").compareTo(r.getTotal()));
    }

    @Test
    void parsesColumnarLbpReceipt() throws Exception {
        String text = Files.readString(Path.of("samples", "receipt_spinneys_lbp.txt"));
        assertInstanceOf(ColumnarLayoutParser.class, selector.select(text));
        Receipt r = selector.parse(text);
        assertEquals("Spinneys Achrafieh", r.getStoreName());
        assertEquals(LocalDate.of(2024, 9, 5), r.getPurchaseDate());
        assertEquals(CurrencyCode.LBP, r.getCurrency());
        assertEquals(4, r.getItems().size());
        assertEquals(0, new BigDecimal("984570").compareTo(r.getTotal()));
        assertEquals(0, new BigDecimal("97570").compareTo(r.getVat()));
    }

    @Test
    void parsesAmountFormats() {
        assertEquals(0, new BigDecimal("1234.56").compareTo(AmountParser.parse("1,234.56").orElseThrow()));
        assertEquals(0, new BigDecimal("1234.56").compareTo(AmountParser.parse("1.234,56").orElseThrow()));
        assertEquals(0, new BigDecimal("150000").compareTo(AmountParser.parse("150,000").orElseThrow()));
        assertEquals(0, new BigDecimal("3.5").compareTo(AmountParser.parse("3,50").orElseThrow()));
    }
}
