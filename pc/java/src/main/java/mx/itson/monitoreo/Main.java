package mx.itson.monitoreo;

import java.awt.*;
import java.sql.*;
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.LocalTime;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.List;
import javax.swing.*;
import javax.swing.table.DefaultTableModel;

/** GUI de consulta histórica para las lecturas almacenadas en MySQL. */
public final class Main extends JFrame {
    private static final Color BACKGROUND = new Color(15, 23, 42);
    private static final Color PANEL = new Color(30, 41, 59);
    private static final Color TEXT = new Color(226, 232, 240);
    private static final DateTimeFormatter DISPLAY_TIME = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss");

    private final JSpinner desde = dateSpinner(LocalDate.now().minusDays(1));
    private final JSpinner hasta = dateSpinner(LocalDate.now());
    private final JLabel estado = new JLabel("Listo para consultar MySQL");
    private final JLabel estadisticas = new JLabel("Sin datos para mostrar");
    private String mysqlPassword;
    private final DefaultTableModel tableModel = new DefaultTableModel(
            new Object[]{"Fecha y hora", "Temp. °C", "Humedad %", "Luz", "Puerta", "Estado", "A/C", "Luz", "Alarma"}, 0) {
        @Override public boolean isCellEditable(int row, int column) { return false; }
    };
    private final JTable tabla = new JTable(tableModel);
    private final PlotPanel graficaTemperatura = new PlotPanel("Temperatura (°C)", new Color(56, 189, 248));
    private final PlotPanel graficaHumedad = new PlotPanel("Humedad (%)", new Color(74, 222, 128));

    private record Lectura(LocalDateTime fecha, Double temperatura, Double humedad,
                           boolean oscuro, boolean puertaAbierta, String estado,
                           boolean acOn, boolean luzOn, boolean buzzerOn) {}

    private Main() {
        super("Monitor de Sala de Servidores | Estadísticas");
        setDefaultCloseOperation(WindowConstants.EXIT_ON_CLOSE);
        setMinimumSize(new Dimension(960, 700));
        setSize(1120, 780);
        getContentPane().setBackground(BACKGROUND);
        setLayout(new BorderLayout(12, 12));
        add(crearEncabezado(), BorderLayout.NORTH);
        add(crearContenido(), BorderLayout.CENTER);
        add(crearBarraEstado(), BorderLayout.SOUTH);
        aplicarEstilos();
        mysqlPassword = System.getenv("MYSQL_PASSWORD");
    }

    private JPanel crearEncabezado() {
        JPanel root = new JPanel(new BorderLayout(8, 8));
        root.setBackground(BACKGROUND);
        root.setBorder(BorderFactory.createEmptyBorder(18, 18, 0, 18));
        JLabel title = new JLabel("Estadísticas del sistema");
        title.setForeground(TEXT);
        title.setFont(title.getFont().deriveFont(Font.BOLD, 24f));
        root.add(title, BorderLayout.NORTH);

        JPanel filtros = new JPanel(new FlowLayout(FlowLayout.LEFT, 10, 8));
        filtros.setBackground(PANEL);
        filtros.setBorder(BorderFactory.createEmptyBorder(4, 8, 4, 8));
        filtros.add(label("Desde")); filtros.add(desde);
        filtros.add(label("Hasta")); filtros.add(hasta);
        JButton boton = new JButton("Consultar período");
        boton.addActionListener(e -> consultar());
        filtros.add(boton);
        root.add(filtros, BorderLayout.CENTER);
        return root;
    }

    private Component crearContenido() {
        JPanel contenido = new JPanel(new BorderLayout(10, 10));
        contenido.setBackground(BACKGROUND);
        contenido.setBorder(BorderFactory.createEmptyBorder(0, 18, 0, 18));
        JPanel graficas = new JPanel(new GridLayout(1, 2, 10, 0));
        graficas.setBackground(BACKGROUND);
        graficas.add(graficaTemperatura);
        graficas.add(graficaHumedad);

        JPanel inferior = new JPanel(new BorderLayout(8, 8));
        inferior.setBackground(PANEL);
        inferior.setBorder(BorderFactory.createEmptyBorder(10, 10, 10, 10));
        estadisticas.setForeground(TEXT);
        inferior.add(estadisticas, BorderLayout.NORTH);
        tabla.setFillsViewportHeight(true);
        tabla.setRowHeight(24);
        JScrollPane scroll = new JScrollPane(tabla);
        inferior.add(scroll, BorderLayout.CENTER);
        contenido.add(graficas, BorderLayout.CENTER);
        contenido.add(inferior, BorderLayout.SOUTH);
        return contenido;
    }

    private JPanel crearBarraEstado() {
        JPanel p = new JPanel(new BorderLayout());
        p.setBackground(BACKGROUND);
        p.setBorder(BorderFactory.createEmptyBorder(0, 20, 12, 20));
        estado.setForeground(new Color(148, 163, 184));
        p.add(estado, BorderLayout.WEST);
        return p;
    }

    private void consultar() {
        LocalDate inicio = ((java.util.Date) desde.getValue()).toInstant().atZone(java.time.ZoneId.systemDefault()).toLocalDate();
        LocalDate fin = ((java.util.Date) hasta.getValue()).toInstant().atZone(java.time.ZoneId.systemDefault()).toLocalDate();
        if (fin.isBefore(inicio)) {
            JOptionPane.showMessageDialog(this, "La fecha Hasta debe ser igual o posterior a Desde.", "Período inválido", JOptionPane.WARNING_MESSAGE);
            return;
        }
        estado.setText("Consultando datos...");
        LocalDateTime fechaInicio = aUtc(inicio.atStartOfDay());
        LocalDateTime fechaFin = aUtc(fin.atTime(LocalTime.MAX));
        new SwingWorker<List<Lectura>, Void>() {
            @Override protected List<Lectura> doInBackground() throws Exception { return leerLecturas(fechaInicio, fechaFin); }
            @Override protected void done() {
                try {
                    List<Lectura> lecturas = get();
                    mostrar(lecturas);
                    estado.setText("Consulta completada: " + lecturas.size() + " lecturas");
                } catch (Exception ex) {
                    Throwable causa = ex.getCause() == null ? ex : ex.getCause();
                    estado.setText("No fue posible consultar MySQL");
                    JOptionPane.showMessageDialog(Main.this,
                            "No se pudo leer la base de datos. Verifica MySQL y las variables MYSQL_URL, MYSQL_USER y MYSQL_PASSWORD.\n\n" + causa.getMessage(),
                            "Error de conexión", JOptionPane.ERROR_MESSAGE);
                }
            }
        }.execute();
    }

    private List<Lectura> leerLecturas(LocalDateTime inicio, LocalDateTime fin) throws SQLException {
        String url = env("MYSQL_URL", "jdbc:mysql://localhost:3306/monitoreo_servidores?serverTimezone=UTC");
        String user = env("MYSQL_USER", "root");
        String sql = "SELECT fecha_hora, temperatura, humedad, oscuro, puerta_abierta, estado, " +
                "ac_on, luz_on, buzzer_on FROM lectura " +
                "WHERE fecha_hora >= ? AND fecha_hora <= ? ORDER BY fecha_hora";
        List<Lectura> result = new ArrayList<>();
        try (Connection connection = DriverManager.getConnection(url, user, mysqlPassword);
             PreparedStatement statement = connection.prepareStatement(sql)) {
            statement.setTimestamp(1, Timestamp.valueOf(inicio));
            statement.setTimestamp(2, Timestamp.valueOf(fin));
            try (ResultSet rs = statement.executeQuery()) {
                while (rs.next()) result.add(new Lectura(rs.getTimestamp("fecha_hora").toLocalDateTime(),
                        nullableDouble(rs, "temperatura"), nullableDouble(rs, "humedad"),
                        rs.getBoolean("oscuro"), rs.getBoolean("puerta_abierta"), rs.getString("estado"),
                        rs.getBoolean("ac_on"), rs.getBoolean("luz_on"), rs.getBoolean("buzzer_on")));
            }
        }
        return result;
    }

    private void mostrar(List<Lectura> lecturas) {
        tableModel.setRowCount(0);
        List<Double> temperaturas = new ArrayList<>(), humedades = new ArrayList<>();
        List<String> etiquetasTemperatura = new ArrayList<>(), etiquetasHumedad = new ArrayList<>();
        int puertaAbierta = 0, ventiladorActivo = 0, luzActiva = 0, alarmaActiva = 0;
        for (Lectura l : lecturas) {
            LocalDateTime horaLocal = l.fecha().atZone(java.time.ZoneOffset.UTC)
                    .withZoneSameInstant(java.time.ZoneId.systemDefault()).toLocalDateTime();
            tableModel.addRow(new Object[]{horaLocal.format(DISPLAY_TIME), formato(l.temperatura()),
                    formato(l.humedad()), l.oscuro() ? "Oscuro" : "Iluminado",
                    l.puertaAbierta() ? "Abierta" : "Cerrada", l.estado(),
                    l.acOn() ? "ON" : "OFF", l.luzOn() ? "ON" : "OFF", l.buzzerOn() ? "ON" : "OFF"});
            String etiqueta = horaLocal.format(DateTimeFormatter.ofPattern("MM-dd HH:mm"));
            if (l.temperatura() != null) { temperaturas.add(l.temperatura()); etiquetasTemperatura.add(etiqueta); }
            if (l.humedad() != null) { humedades.add(l.humedad()); etiquetasHumedad.add(etiqueta); }
            if (l.puertaAbierta()) puertaAbierta++;
            if (l.acOn()) ventiladorActivo++;
            if (l.luzOn()) luzActiva++;
            if (l.buzzerOn()) alarmaActiva++;
        }
        graficaTemperatura.setDatos(etiquetasTemperatura, temperaturas);
        graficaHumedad.setDatos(etiquetasHumedad, humedades);
        if (lecturas.isEmpty()) {
            estadisticas.setText("No hay lecturas en el período seleccionado.");
        } else {
            estadisticas.setText(String.format("Registros: %d | Temp. media/mín/máx: %s / %s / %s °C | Humedad media/mín/máx: %s / %s / %s %% | Puerta abierta: %d | Ventilador: %d | Luz: %d | Alarma: %d",
                    lecturas.size(), estadistica(temperaturas, 0), estadistica(temperaturas, 1), estadistica(temperaturas, 2),
                    estadistica(humedades, 0), estadistica(humedades, 1), estadistica(humedades, 2),
                    puertaAbierta, ventiladorActivo, luzActiva, alarmaActiva));
        }
    }

    private static Double nullableDouble(ResultSet rs, String column) throws SQLException {
        double value = rs.getDouble(column);
        return rs.wasNull() ? null : value;
    }
    private static String formato(Double value) { return value == null ? "--" : String.format("%.1f", value); }
    private static String estadistica(List<Double> values, int tipo) {
        if (values.isEmpty()) return "--";
        double result = switch (tipo) {
            case 0 -> values.stream().mapToDouble(Double::doubleValue).average().orElseThrow();
            case 1 -> values.stream().mapToDouble(Double::doubleValue).min().orElseThrow();
            default -> values.stream().mapToDouble(Double::doubleValue).max().orElseThrow();
        };
        return String.format("%.1f", result);
    }
    private static LocalDateTime aUtc(LocalDateTime local) {
        return local.atZone(java.time.ZoneId.systemDefault()).withZoneSameInstant(java.time.ZoneOffset.UTC).toLocalDateTime();
    }
    private static String env(String key, String fallback) { String value = System.getenv(key); return value == null ? fallback : value; }
    private static JLabel label(String text) { JLabel l = new JLabel(text); l.setForeground(TEXT); return l; }

    private void aplicarEstilos() {
        tabla.setBackground(PANEL); tabla.setForeground(TEXT); tabla.setGridColor(new Color(51, 65, 85));
        tabla.getTableHeader().setBackground(new Color(51, 65, 85));
        tabla.getTableHeader().setForeground(TEXT);
        tabla.setSelectionBackground(new Color(3, 105, 161));
    }

    private static JSpinner dateSpinner(LocalDate value) {
        java.util.Date date = java.util.Date.from(value.atStartOfDay(java.time.ZoneId.systemDefault()).toInstant());
        JSpinner spinner = new JSpinner(new SpinnerDateModel(date, null, null, java.util.Calendar.DAY_OF_MONTH));
        spinner.setEditor(new JSpinner.DateEditor(spinner, "yyyy-MM-dd"));
        return spinner;
    }

    private static final class PlotPanel extends JPanel {
        private final String title;
        private final Color line;
        private List<Double> values = List.of();
        private List<String> labels = List.of();
        PlotPanel(String title, Color line) {
            this.title = title; this.line = line; setBackground(PANEL);
            setBorder(BorderFactory.createEmptyBorder(12, 12, 12, 12));
        }
        void setDatos(List<String> labels, List<Double> values) { this.labels = List.copyOf(labels); this.values = List.copyOf(values); repaint(); }
        @Override protected void paintComponent(Graphics g) {
            super.paintComponent(g);
            Graphics2D g2 = (Graphics2D) g.create();
            g2.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
            int left = 48, right = 16, top = 34, bottom = 38;
            int w = getWidth() - left - right, h = getHeight() - top - bottom;
            g2.setColor(TEXT); g2.drawString(title, left, 20);
            if (values.isEmpty() || w <= 0 || h <= 0) { g2.setColor(new Color(148,163,184)); g2.drawString("Sin lecturas para graficar", left, top + 24); g2.dispose(); return; }
            double min = values.stream().mapToDouble(Double::doubleValue).min().orElse(0);
            double max = values.stream().mapToDouble(Double::doubleValue).max().orElse(1);
            if (max == min) { max += 1; min -= 1; }
            g2.setFont(getFont().deriveFont(10f));
            for (int i = 0; i <= 4; i++) {
                int y = top + h - i * h / 4;
                g2.setColor(new Color(51, 65, 85)); g2.drawLine(left, y, left + w, y);
                g2.setColor(new Color(148, 163, 184));
                g2.drawString(String.format("%.1f", min + (max - min) * i / 4), 2, y + 4);
            }
            g2.setColor(line); g2.setStroke(new BasicStroke(2f));
            int n = values.size();
            for (int i = 0; i < n; i++) {
                int x = left + (n == 1 ? w / 2 : i * w / (n - 1));
                int y = top + h - (int)((values.get(i) - min) / (max - min) * h);
                if (i > 0) {
                    int px = left + (n == 1 ? w / 2 : (i - 1) * w / (n - 1));
                    int py = top + h - (int)((values.get(i - 1) - min) / (max - min) * h);
                    g2.drawLine(px, py, x, y);
                }
                g2.fillOval(x - 3, y - 3, 6, 6);
            }
            g2.setColor(new Color(148,163,184));
            g2.drawString(labels.get(0), left, top + h + 20);
            if (labels.size() > 1) {
                String last = labels.get(labels.size() - 1);
                g2.drawString(last, Math.max(left, left + w - g2.getFontMetrics().stringWidth(last)), top + h + 20);
            }
            g2.dispose();
        }
    }

    public static void main(String[] args) {
        SwingUtilities.invokeLater(() -> {
            Main app = new Main();
            app.setVisible(true);
            if (app.mysqlPassword == null) {
                JPasswordField passwordField = new JPasswordField(20);
                int opcion = JOptionPane.showConfirmDialog(app, passwordField,
                        "Contraseña de MySQL (puede dejarse vacía si así está configurado root)",
                        JOptionPane.OK_CANCEL_OPTION, JOptionPane.PLAIN_MESSAGE);
                if (opcion != JOptionPane.OK_OPTION) {
                    app.dispose();
                    return;
                }
                app.mysqlPassword = new String(passwordField.getPassword());
            }
            app.consultar();
        });
    }
}
