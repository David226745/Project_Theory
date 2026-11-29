package com.receiptscanner.categorization;

import com.receiptscanner.exception.CategorizationException;
import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.util.List;
import java.util.Optional;

/**
 * Runs a chain of {@link CategorizationStrategy} objects over each item and
 * falls back to an {@link UnknownCategoryHandler}; any rule the handler
 * returns is saved so the same item is recognized next time.
 */
public class ItemCategorizer {

    private final List<CategorizationStrategy> strategies;
    private final CategoryRuleRepository rules;

    /**
     * Creates the categorizer.
     *
     * @param strategies strategies in priority order
     * @param rules      repository where newly learned rules are saved
     */
    public ItemCategorizer(List<CategorizationStrategy> strategies, CategoryRuleRepository rules) {
        this.strategies = List.copyOf(strategies);
        this.rules = rules;
    }

    /**
     * Categorizes every item of the receipt.
     *
     * @param receipt   the receipt
     * @param overwrite {@code true} to recategorize items that already have a category
     * @param unknown   handler for items no strategy recognizes
     * @return the number of items left uncategorized
     * @throws CategorizationException if a new rule cannot be saved
     */
    public int categorize(Receipt receipt, boolean overwrite, UnknownCategoryHandler unknown)
            throws CategorizationException {
        int left = 0;
        for (LineItem item : receipt.getItems()) {
            if (item.isCategorized() && !overwrite) {
                continue;
            }
            Optional<String> category = categorizeAutomatically(item, receipt);
            if (category.isPresent()) {
                item.setCategory(category.get());
                continue;
            }
            Optional<UnknownCategoryHandler.CategoryDecision> decision = unknown.resolve(item, receipt);
            if (decision.isEmpty()) {
                left++;
                continue;
            }
            UnknownCategoryHandler.CategoryDecision d = decision.get();
            item.setCategory(d.category());
            if (d.ruleKey() != null && !d.ruleKey().isBlank()) {
                if (d.storeRule()) {
                    rules.addStoreRule(d.ruleKey(), d.category());
                } else {
                    rules.addKeywordRule(d.ruleKey(), d.category());
                }
            }
        }
        return left;
    }

    /**
     * Asks each strategy in turn; the first answer wins.
     *
     * @param item    the item
     * @param receipt its receipt
     * @return the category, if any strategy recognizes the item
     */
    public Optional<String> categorizeAutomatically(LineItem item, Receipt receipt) {
        for (CategorizationStrategy s : strategies) {
            Optional<String> c = s.categorize(item, receipt);
            if (c.isPresent()) {
                return c;
            }
        }
        return Optional.empty();
    }
}
