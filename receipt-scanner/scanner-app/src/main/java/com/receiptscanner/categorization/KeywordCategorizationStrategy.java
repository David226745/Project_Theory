package com.receiptscanner.categorization;

import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.util.Optional;

/**
 * Categorizes an item when its name contains a known keyword
 * (e.g. "Whole Milk 1L" contains "milk", so it is Groceries).
 */
public class KeywordCategorizationStrategy extends AbstractRuleBasedStrategy {

    /**
     * Creates the strategy.
     *
     * @param rules rule repository
     */
    public KeywordCategorizationStrategy(CategoryRuleRepository rules) {
        super(rules);
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Keyword rules";
    }

    /** {@inheritDoc} */
    @Override
    public Optional<String> categorize(LineItem item, Receipt receipt) {
        return rules().findByKeyword(item.getName());
    }
}
