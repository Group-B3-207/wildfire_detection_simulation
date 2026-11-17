package org.contikios.cooja.plugins.skins;

import java.lang.Math;
import java.net.URI;
import java.net.URL;
import java.util.Scanner;
import java.awt.Color;
import java.awt.Graphics;
import java.awt.Image;
import java.awt.Point;
import java.io.File;

import org.contikios.cooja.ClassDescription;
import org.contikios.cooja.Mote;
import org.contikios.cooja.Simulation;
import org.contikios.cooja.plugins.Visualizer;
import org.contikios.cooja.plugins.VisualizerSkin;
import org.contikios.cooja.interfaces.Position;

import javax.imageio.ImageIO;
import javax.swing.ImageIcon;
import javax.swing.Timer;

@ClassDescription("Custom visualizer")
public class CustomVisualizerSkin implements VisualizerSkin {
    private Visualizer visualizer;
    private float angle = 0;
    private Timer timer;
    private Image img = null;

    @Override
    public void setActive(Simulation simulation, Visualizer vis) {
        this.visualizer = vis;
        try {

            URL imageURL = getClass().getResource("/images/gorilla.jpg");
            ImageIcon icon = new ImageIcon(imageURL);

            URL cool_file = getClass().getResource("/data/test.txt");
            File file = new File(cool_file.toURI());
            Scanner my_reader = new Scanner(file);
            while (my_reader.hasNextLine()) {
                String data = my_reader.nextLine();
                System.out.println(data);
            }
            my_reader.close();

            this.img = icon.getImage();
            if (this.img == null) {
                System.err.println("ImageIO returned null: no reader for this format");
            }

        } catch (Exception e) {
            e.printStackTrace();
        }

        // Fires every 40 ms (~25 frames per second) on the Swing event thread.
        timer = new Timer(40, e -> {
            angle += 0.1;
            visualizer.repaint(); // triggers paintComponent -> your paint method
        });
        timer.start();
    }

    @Override
    public void setInactive() {
        if (timer != null) {
            timer.stop(); // important, otherwise it keeps running forever
            timer = null;
        }
    }

    @Override
    public Color[] getColorOf(Mote mote) {
        return null;
    }

    @Override
    public void paintBeforeMotes(Graphics g) {
        double radius = 500;
        int small_radius = 50;

        double x_position = Math.cos(this.angle) * radius;
        double y_position = Math.sin(this.angle) * radius;
        Position center = visualizer.transformPixelToPosition(0, 0);
        center.setCoordinates(50, 50, 0);

        Point position1 = visualizer.transformPositionToPixel(x_position + center.getXCoordinate(),
                y_position + center.getYCoordinate(), 0);
        g.setColor(Color.BLUE);
        g.fillOval((int) position1.x - small_radius / 2, (int) position1.y - small_radius / 2, small_radius,
                small_radius);
        angle += 0.1;

        Point position2 = visualizer.transformPositionToPixel(0,
                0, 0);
        g.drawImage(img, position2.x, position2.y, null);

    }

    @Override
    public void paintAfterMotes(Graphics g) {
    }

    @Override
    public Visualizer getVisualizer() {
        return visualizer;
    }
}
