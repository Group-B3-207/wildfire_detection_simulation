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

@ClassDescription("Sinkhole visualizer")
public class SinkholeVisualizerSkin implements VisualizerSkin {
    private Visualizer visualizer;

    @Override
    public void setActive(Simulation simulation, Visualizer vis) {
    }

    @Override
    public void setInactive() {
    }

    @Override
    public Color[] getColorOf(Mote mote) {
        Color[] col = { new Color(90, 90, 90) };
        return null;
    }

    @Override
    public void paintBeforeMotes(Graphics g) {
    }

    @Override
    public void paintAfterMotes(Graphics g) {
    }

    @Override
    public Visualizer getVisualizer() {
        return visualizer;
    }
}
