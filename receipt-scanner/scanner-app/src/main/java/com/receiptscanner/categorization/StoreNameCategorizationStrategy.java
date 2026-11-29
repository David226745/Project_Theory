package com.receiptscanner.categorization;

import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.util.Optional;

/**
 * Categorizes every item of a receipt by its store, for single-purpose stores
 * (a pharmacy sells Health items, a petrol station sells Transport).
 */
public class StoreNameCategorizationStrategy extends AbstractRuleBasedStrategy {

    /**
     * Creates the strategy.
     *
     * @param rules rule repository
     */
    public StoreNameCategorizationStrategy(CategoryRuleRepository rules) {
        super(rules);
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Store-name rules";
    }

    /** {@inheritDoc} */
    @Override
    public Optional<String> categorize(LineItem item, Receipt receipt) {
        return rules().findByStore(receipt.getStoreName());
    }
}
