package com.receiptscanner.categorization;

/**
 * Base for strategies that look up rules in a {@link CategoryRuleRepository}.
 */
public abstract class AbstractRuleBasedStrategy implements CategorizationStrategy {

    private final CategoryRuleRepository rules;

    /**
     * Creates the strategy.
     *
     * @param rules rule repository
     */
    protected AbstractRuleBasedStrategy(CategoryRuleRepository rules) {
        this.rules = rules;
    }

    /**
     * Returns the rule repository.
     *
     * @return the rules
     */
    protected CategoryRuleRepository rules() {
        return rules;
    }
}
