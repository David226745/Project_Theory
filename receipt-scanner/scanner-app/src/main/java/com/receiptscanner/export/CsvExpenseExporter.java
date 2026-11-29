package com.receiptscanner.export;

import com.opencsv.CSVReader;
import com.opencsv.CSVWriter;
import com.opencsv.exceptions.CsvValidationException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.io.IOException;
import java.io.Reader;
import java.io.Writer;
import java.math.BigDecimal;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Exports expenses as CSV with OpenCSV. CSV is flat, so there is one row per
 * line item and the receipt columns are repeated; loading groups rows back
 * into receipts by id. A receipt without items is written as one row with
 * empty item columns.
 */
public class CsvExpenseExporter extends AbstractFileExporter {

    private static final String[] HEADER = {
            "receiptId", "store", "date", "currency", "vat", "total", "sourceFile",
            "itemName", "quantity", "unitPrice", "itemCategory"};

    /** {@inheritDoc} */
    @Override
    public String getFormatName() {
        return "CSV";
    }

    /** {@inheritDoc} */
    @Override
    public String getFileExtension() {
        return "csv";
    }

    /** {@inheritDoc} */
    @Override
    protected void write(List<Receipt> receipts, Path file) throws IOException {
        try (Writer w = Files.newBufferedWriter(file, StandardCharsets.UTF_8);
             CSVWriter csv = new CSVWriter(w)) {
            csv.writeNext(HEADER);
            for (Receipt r : receipts) {
                if (r.getItems().isEmpty()) {
                    csv.writeNext(row(r, null));
                }
                for (LineItem i : r.getItems()) {
                    csv.writeNext(row(r, i));
                }
            }
        }
    }

    private static String[] row(Receipt r, LineItem i) {
        return new String[]{
                r.getId(), nz(r.getStoreName()), r.getPurchaseDate() == null ? "" : r.getPurchaseDate().toString(),
                r.getCurrency() == null ? "" : r.getCurrency().name(), plain(r.getVat()), plain(r.getTotal()),
                nz(r.getSourceFile()),
                i == null ? "" : nz(i.getName()), i == null ? "" : String.valueOf(i.getQuantity()),
                i == null ? "" : plain(i.getUnitPrice()), i == null ? "" : nz(i.getCategory())};
    }

    /** {@inheritDoc} */
    @Override
    protected List<Receipt> read(Path file) throws IOException {
        Map<String, Receipt> byId = new LinkedHashMap<>();
        try (Reader rd = Files.newBufferedReader(file, StandardCharsets.UTF_8);
             CSVReader csv = new CSVReader(rd)) {
            String[] row = csv.readNext(); // header
            int line = 1;
            while ((row = csv.readNext()) != null) {
                line++;
                if (row.length < HEADER.length) {
                    throw new IOException("Line " + line + " has " + row.length + " columns, expected " + HEADER.length);
                }
                Receipt r = byId.get(row[0]);
                if (r == null) {
                    r = new Receipt();
                    r.setId(row[0]);
                    r.setStoreName(row[1]);
                    r.setPurchaseDate(row[2].isBlank() ? null : LocalDate.parse(row[2]));
                    r.setCurrency(CurrencyCode.fromText(row[3]).orElse(null));
                    r.setVat(decimal(row[4]));
                    r.setTotal(decimal(row[5]));
                    r.setSourceFile(row[6].isBlank() ? null : row[6]);
                    byId.put(row[0], r);
                }
                if (!row[7].isBlank()) {
                    LineItem item = new LineItem(row[7], Integer.parseInt(row[8]), decimal(row[9]));
                    item.setCategory(row[10].isBlank() ? null : row[10]);
                    r.addItem(item);
                }
            }
        } catch (CsvValidationException e) {
            throw new IOException("Malformed CSV: " + e.getMessage(), e);
        }
        return new ArrayList<>(byId.values());
    }

    private static String nz(String s) {
        return s == null ? "" : s;
    }

    private static String plain(BigDecimal d) {
        return d == null ? "" : d.toPlainString();
    }

    private static BigDecimal decimal(String s) {
        return s == null || s.isBlank() ? BigDecimal.ZERO : new BigDecimal(s.trim());
    }
}
