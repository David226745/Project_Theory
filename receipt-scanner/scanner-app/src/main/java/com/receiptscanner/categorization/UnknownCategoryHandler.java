package com.receiptscanner.categorization;

import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.util.Optional;

/**
 * Called when no strategy recognizes an item, typically to ask the user.
 */
@FunctionalInterface
public interface UnknownCategoryHandler {

    /**
     * Decides how to categorize an unknown item.
     *
     * @param item    the unknown item
     * @param receipt its receipt
     * @return the user's decision, or empty to leave the item uncategorized
     */
    Optional<CategoryDecision> resolve(LineItem item, Receipt receipt);

    /**
     * The answer for an unknown item.
     *
     * @param category the chosen category
     * @param ruleKey  keyword (or store fragment) to remember, or {@code null} to not save a rule
     * @param storeRule {@code true} to save a store rule instead of a keyword rule
     */
    record CategoryDecision(String category, String ruleKey, boolean storeRule) {
    }
}
