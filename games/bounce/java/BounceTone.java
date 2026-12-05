import com.nokia.mid.sound.Sound;
import javax.microedition.media.Manager;
import javax.microedition.media.MediaException;
import javax.microedition.media.Player;
import java.io.IOException;

public final class BounceTone extends Sound {
    private final Player player;
    private int loopCount = 1;

    private BounceTone(Player player) {
        super(new byte[0], Sound.FORMAT_TONE);
        this.player = player;
    }

    public static Sound load(String name) {
        try {
            Player player = Manager.createPlayer(name + ".mid");
            player.prefetch();
            return new BounceTone(player);
        } catch (IOException e) {
            return new Sound(1000, 100);
        } catch (MediaException e) {
            return new Sound(1000, 100);
        }
    }

    public void play(int count) {
        try {
            int loops = count == 0 ? -1 : count;
            if (loopCount != loops) {
                player.stop();
                player.setLoopCount(loops);
                loopCount = loops;
            }
            player.setMediaTime(0);
            player.start();
        } catch (MediaException e) {
            new Sound(1000, 100).play(count);
        }
    }
}
