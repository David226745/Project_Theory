package com.receiptscanner.cli;

/**
 * One entry of the main menu.
 *
 * @param key    what the user types
 * @param label  text shown in the menu
 * @param action what happens when chosen
 */
public record MenuOption(String key, String label, MenuAction action) {

    /**
     * A menu action. May throw any checked application exception; the menu
     * loop reports it and returns to the menu.
     */
    @FunctionalInterface
    public interface MenuAction {

        /**
         * Runs the action.
         *
         * @throws Exception any failure, reported to the user
         */
        void run() throws Exception;
    }
}
