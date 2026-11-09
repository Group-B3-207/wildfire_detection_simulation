/*
 * Copyright (c) 2009, Swedish Institute of Computer Science.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the Institute nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE INSTITUTE AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE INSTITUTE OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 *
 */

package org.contikios.cooja.plugins.skins;

import java.awt.Color;
import java.awt.Graphics;
import java.awt.Point;
import org.contikios.cooja.ClassDescription;
import org.contikios.cooja.Mote;
import org.contikios.cooja.Simulation;
import org.contikios.cooja.interfaces.Position;
import org.contikios.cooja.plugins.Visualizer;
import org.contikios.cooja.plugins.VisualizerSkin;

/**
 * Visualizer skin malicious state.
 * <p>
 * Paints the three-dimensional mote position on the right-hand side of the
 * mote.
 *
 * @author Fredrik Osterlind
 */
@ClassDescription("Malicious state")
public class MaliciousVisualizerSkin implements VisualizerSkin {
    private Simulation simulation;
    private Visualizer visualizer;

    private Color active_colour = new Color(125, 255, 125);
    private Color inactive_colour = new Color(255, 125, 125);

    @Override
    public void setActive(Simulation simulation, Visualizer vis) {
        this.simulation = simulation;
        this.visualizer = vis;
    }

    @Override
    public void setInactive() {
    }

    @Override
    public Color[] getColorOf(Mote mote) {
        return null;
    }

    @Override
    public void paintBeforeMotes(Graphics g) {
    }

    private void set_active_color(Graphics g, Boolean active) {
        if (active) {
            g.setColor(this.active_colour);
        } else {
            g.setColor(this.inactive_colour);
        }
    }

    @Override
    public void paintAfterMotes(Graphics g) {

        /* Paint position coordinates right of motes */
        Mote[] allMotes = simulation.getMotes();
        for (Mote mote : allMotes) {
            Object temp_obj = mote.getProperty("malicious");
            if (temp_obj == null) {

                System.out.println("No malicliuos in mote");
                continue;
            }
            Boolean is_malicious = (Boolean) temp_obj;
            if (!is_malicious) {
                continue;
            }

            System.out.println("Mote do be malicious");
            Position pos = mote.getInterfaces().getPosition();
            Point pixel = visualizer.transformPositionToPixel(pos);

            Boolean sinkhole_active = (Boolean) mote.getProperty("sinkhole");
            Boolean selective_forwarding_active = (Boolean) mote.getProperty("selective_forwarding");
            Boolean blackhole_active = (Boolean) mote.getProperty("blackhole");
            if (sinkhole_active == null || selective_forwarding_active == null || blackhole_active == null) {
                System.out.println("Malicious is null");
                continue;
            }

            System.out.println("Printing malicious");

            this.set_active_color(g, sinkhole_active);
            g.drawString("Sinkhole", pixel.x + Visualizer.MOTE_RADIUS + 4, pixel.y + 4);

            this.set_active_color(g, selective_forwarding_active);
            g.drawString("Selective forwarding", pixel.x + Visualizer.MOTE_RADIUS + 4,
                    pixel.y + 4 + Visualizer.MOTE_RADIUS * 2);

            this.set_active_color(g, blackhole_active);
            g.drawString("Blackhole", pixel.x + Visualizer.MOTE_RADIUS + 4,
                    pixel.y + 4 + 2 * Visualizer.MOTE_RADIUS * 2);
        }
    }

    @Override
    public Visualizer getVisualizer() {
        return visualizer;
    }
}
