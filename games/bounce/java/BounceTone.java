import com.nokia.mid.sound.Sound;
import javax.microedition.media.Manager;
import javax.microedition.media.MediaException;
import javax.microedition.media.Player;
import java.io.IOException;

public final class BounceTone extends Sound {
    private final Player player;

    private BounceTone(Player player) {
        super(1000, 1);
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
            player.stop();
            player.setMediaTime(0);
            player.setLoopCount(count == 0 ? -1 : count);
            player.start();
        } catch (MediaException e) {
            super.play(count);
        }
    }
}
