package com.receiptscanner.cli;

import com.receiptscanner.exception.ValidationException;
import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.io.PrintStream;
import java.math.BigDecimal;

/**
 * Interactive screen for reviewing and correcting the fields extracted from a
 * receipt. The user cannot leave until the receipt passes validation (or
 * explicitly discards it).
 */
public class ReceiptEditor {

    private final ConsoleInput input;
    private final PrintStream out;

    /**
     * Creates the editor.
     *
     * @param input console input
     * @param out   console output
     */
    public ReceiptEditor(ConsoleInput input, PrintStream out) {
        this.input = input;
        this.out = out;
    }

    /**
     * Prints a receipt in detail.
     *
     * @param r the receipt
     */
    public void print(Receipt r) {
        out.println("\n----------------------------------------------------------------");
        out.println(" Store    : " + valueOrMissing(r.getStoreName()));
        out.println(" Date     : " + valueOrMissing(r.getPurchaseDate()));
        out.println(" Currency : " + r.getCurrency());
        out.println(" Items    :");
        for (int i = 0; i < r.getItems().size(); i++) {
            out.printf("   %2d. %s%n", i + 1, r.getItems().get(i));
        }
        out.println(" Subtotal : " + r.getItemsSubtotal().toPlainString());
        out.println(" VAT      : " + r.getVat().toPlainString());
        out.println(" Total    : " + (r.getTotal() == null ? "<missing>" : r.getTotal().toPlainString()));
        BigDecimal expected = r.getItemsSubtotal().add(r.getVat());
        if (r.getTotal() != null && !r.getItems().isEmpty() && expected.compareTo(r.getTotal()) != 0) {
            out.println(" ! Items + VAT = " + expected.toPlainString() + " does not match the total."
                    + " Check for misread items (VAT may already be included in prices).");
        }
        out.println("----------------------------------------------------------------");
    }

    private static String valueOrMissing(Object o) {
        return o == null ? "<missing>" : o.toString();
    }

    /**
     * Lets the user correct the receipt until it is valid.
     *
     * @param r the receipt to edit in place
     * @return {@code true} if the user accepted it, {@code false} if discarded
     */
    public boolean review(Receipt r) {
        while (true) {
            print(r);
            out.println(" 1) Store   2) Date   3) Currency   4) VAT   5) Total");
            out.println(" 6) Edit item   7) Add item   8) Remove item   9) Show raw OCR text");
            out.println(" 0) Accept      X) Discard");
            String choice = input.line("Choice: ").toUpperCase();
            switch (choice) {
                case "1" -> r.setStoreName(input.text("Store name", r.getStoreName()));
                case "2" -> r.setPurchaseDate(input.date("Purchase date", r.getPurchaseDate()));
                case "3" -> r.setCurrency(input.currency("Currency", r.getCurrency()));
                case "4" -> r.setVat(input.amount("VAT", r.getVat()));
                case "5" -> r.setTotal(input.amount("Total", r.getTotal()));
                case "6" -> editItem(r);
                case "7" -> r.addItem(readItem(new LineItem()));
                case "8" -> removeItem(r);
                case "9" -> out.println(r.getRawText() == null ? "(no raw text)" : r.getRawText());
                case "0" -> {
                    try {
                        r.validate();
                        return true;
                    } catch (ValidationException e) {
                        out.println(" Cannot accept yet: " + e.getMessage());
                    }
                }
                case "X" -> {
                    if (input.yesNo("Discard this receipt?", false)) {
                        return false;
                    }
                }
                default -> out.println(" Unknown option.");
            }
        }
    }

    private void editItem(Receipt r) {
        if (r.getItems().isEmpty()) {
            out.println(" No items.");
            return;
        }
        int n = input.integer("Item number", 1, r.getItems().size(), null);
        readItem(r.getItems().get(n - 1));
    }

    private void removeItem(Receipt r) {
        if (r.getItems().isEmpty()) {
            out.println(" No items.");
            return;
        }
        int n = input.integer("Item number to remove", 1, r.getItems().size(), null);
        out.println(" Removed: " + r.removeItem(n - 1).getName());
    }

    private LineItem readItem(LineItem item) {
        item.setName(input.text("Item name", item.getName()));
        item.setQuantity(input.integer("Quantity", 1, 100_000, item.getQuantity()));
        item.setUnitPrice(input.amount("Unit price", item.getUnitPrice()));
        return item;
    }
}
