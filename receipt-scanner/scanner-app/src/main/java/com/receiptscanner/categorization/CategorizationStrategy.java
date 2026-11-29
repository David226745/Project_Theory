package com.receiptscanner.categorization;

import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.util.Optional;

/**
 * Strategy that tries to determine the category of one item.
 */
public interface CategorizationStrategy {

    /**
     * Returns the strategy name.
     *
     * @return name for display
     */
    String getName();

    /**
     * Tries to categorize the item.
     *
     * @param item    the item
     * @param receipt the receipt the item belongs to (gives access to the store)
     * @return the category, or empty if this strategy cannot decide
     */
    Optional<String> categorize(LineItem item, Receipt receipt);
}
