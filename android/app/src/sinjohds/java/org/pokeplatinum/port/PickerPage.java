package org.pokeplatinum.port;

/**
 * Something the picker's list shows in place of the games (add a game, setup, an update): lines of text and buttons
 * the D-pad and A, or a finger, choose among.
 */
interface PickerPage {
    /** Fills the list. Called again after LauncherActivity.refresh(). */
    void fill(Lines list);

    /** B. False: the page stays. True: the picker goes back to the games. */
    boolean back();

    /** What a page puts in the list. */
    interface Lines {
        void heading(String words);

        void text(String words);

        /** A button the full width of the list. color 0: the list's plain one. */
        void button(String words, int color, boolean enabled, Runnable chosen);

        /** A line with a switch showing on; choosing it runs flip. */
        void toggle(String words, boolean on, Runnable flip);
    }
}
