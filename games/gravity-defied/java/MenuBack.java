/** Preserve a new high score if Menu leaves the name prompt before OK is pressed. */
public final class MenuBack {
    private static e resultScreen;
    private static j confirmScore;

    public static void finishRace(final m menus) {
        nanojava.Storage.transaction(new Runnable() {
            public void run() {
                menus.b(); // Record the result and calculate unlocks.
                menus.f(); // Persist the updated track and league state.
            }
        });
    }

    public static void addScoreConfirmation(e screen, j ok) {
        resultScreen = screen;
        confirmScore = ok;
        screen.a(ok);
    }

    public static void showSavedResult(m menus, e screen, boolean keepSelection) {
        resultScreen = null;
        confirmScore = null;
        menus.a(screen, keepSelection);
    }

    public static void beforeBack(m menus) {
        if (resultScreen != null && menus.a() == resultScreen) {
            menus.a(confirmScore);
        }
    }
}
