#ifndef HTML_CONTENT_H
#define HTML_CONTENT_H

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Pocket Spectrometer</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            background-color: #121212;
            color: #ffffff;
            margin: 0;
            padding: 20px;
            text-align: center;
        }
        h1 { color: #03DAC6; margin-bottom: 5px; }
        .subtitle { color: #888; font-size: 13px; margin-bottom: 25px; }
        .container { max-width: 860px; margin: 0 auto; }
        .chart-container {
            height: 300px;
            margin: 20px 0;
            position: relative;
            border: 1px solid #333;
            border-radius: 5px;
            padding: 10px;
            background-color: #1e1e1e;
        }
        .bar {
            position: absolute;
            bottom: 40px;
            width: 20px;
            border-radius: 3px 3px 0 0;
            transition: height 0.3s ease;
        }
        .bar-label {
            position: absolute;
            bottom: 5px;
            width: 20px;
            text-align: center;
            font-size: 9px;
            color: #03DAC6;
        }
        .value-label {
            position: absolute;
            width: 20px;
            text-align: center;
            font-size: 9px;
            color: white;
        }
        .info-panel {
            background-color: #1e1e1e;
            border-radius: 5px;
            padding: 15px;
            margin-bottom: 20px;
            text-align: left;
        }
        .info-item { margin: 8px 0; }
        .info-label { color: #03DAC6; display: inline-block; width: 160px; }
        .button {
            background-color: #03DAC6;
            color: #121212;
            border: none;
            padding: 10px 18px;
            font-size: 15px;
            margin: 6px 4px;
            cursor: pointer;
            border-radius: 5px;
            transition: background-color 0.3s;
        }
        .button:hover { background-color: #018786; }
        #status { margin-top: 10px; color: #CF6679; height: 20px; }
        .save-container {
            margin-top: 16px;
            background-color: #1e1e1e;
            border-radius: 5px;
            padding: 12px;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>Pocket Spectrometer</h1>
        <div class="subtitle">AS7343 &mdash; 12 spectral channels (405&ndash;855 nm)</div>

        <div class="info-panel">
            <div class="info-item">
                <span class="info-label">Selected channel:</span>
                <span id="selected-wavelength">FZ/450 (450nm)</span>
            </div>
            <div class="info-item">
                <span class="info-label">Gain:</span>
                <span id="gain-value">x8</span>
            </div>
            <div class="info-item">
                <span class="info-label">Integration Time:</span>
                <span id="integration-time">50ms</span>
            </div>
        </div>

        <div class="chart-container" id="chart"></div>

        <button class="button" onclick="takeMeasurement()">Take Measurement</button>
        <button class="button" onclick="changeWavelength()">Change Channel</button>
        <button class="button" onclick="adjustGain()">Adjust Gain</button>
        <button class="button" onclick="adjustIntegration()">Adjust Integration</button>

        <div class="save-container">
            <button class="button" onclick="downloadData()">Download Data (CSV)</button>
        </div>
        <div id="status"></div>
    </div>

    <script>
        // Colours approximating the 12 AS7343 spectral channels in wavelength order
        const CHANNEL_COLORS = [
            '#7B00FF', // F1  405nm – deep violet
            '#9400D3', // F2  425nm – violet
            '#0000FF', // FZ  450nm – blue
            '#007FFF', // F3  475nm – blue-cyan
            '#00CFCF', // F4  515nm – cyan-green
            '#00CC00', // F5  550nm – green
            '#80FF00', // FY  555nm – yellow-green
            '#FF8000', // FXL 600nm – orange
            '#FF2000', // F6  640nm – orange-red
            '#CC0000', // F7  690nm – deep red
            '#800000', // F8  745nm – dark red
            '#808080'  // NIR 855nm – grey
        ];

        let spectralData = {
            wavelengths: [405, 425, 450, 475, 515, 550, 555, 600, 640, 690, 745, 855],
            names: ["F1/405","F2/425","FZ/450","F3/475","F4/515",
                    "F5/550","FY/555","FXL/600","F6/640","F7/690","F8/745","NIR/855"],
            values: [100,150,300,250,200,180,175,220,190,140,110,60],
            gain: 8,
            integration_time: 50,
            selected_index: 2
        };

        function updateChart() {
            const container = document.getElementById('chart');
            container.innerHTML = '';
            const n       = spectralData.wavelengths.length;
            const maxVal  = Math.max(...spectralData.values) || 1;
            const cw      = container.offsetWidth - 20;
            const barW    = 20;
            const spacing = (cw - barW * n) / (n + 1);

            for (let i = 0; i < n; i++) {
                const barH   = Math.max(2, (spectralData.values[i] / maxVal) * 220);
                const left   = spacing + i * (barW + spacing);
                const color  = (i < CHANNEL_COLORS.length) ? CHANNEL_COLORS[i] : '#888';
                const isSelected = (i === spectralData.selected_index);

                const bar = document.createElement('div');
                bar.className = 'bar';
                bar.style.left   = left + 'px';
                bar.style.height = barH + 'px';
                bar.style.width  = barW + 'px';
                bar.style.backgroundColor = isSelected ? '#BB86FC' : color;
                if (isSelected) bar.style.boxShadow = '0 0 8px #BB86FC';

                const lbl = document.createElement('div');
                lbl.className   = 'bar-label';
                lbl.style.left  = left + 'px';
                lbl.style.width = barW + 'px';
                lbl.textContent = spectralData.wavelengths[i];

                const valLbl = document.createElement('div');
                valLbl.className   = 'value-label';
                valLbl.style.left  = left + 'px';
                valLbl.style.width = barW + 'px';
                valLbl.style.bottom = (barH + 44) + 'px';
                valLbl.textContent = spectralData.values[i];

                container.appendChild(bar);
                container.appendChild(lbl);
                container.appendChild(valLbl);
            }

            document.getElementById('selected-wavelength').textContent =
                spectralData.names[spectralData.selected_index] +
                ' (' + spectralData.wavelengths[spectralData.selected_index] + 'nm)';
            document.getElementById('gain-value').textContent   = 'x' + spectralData.gain;
            document.getElementById('integration-time').textContent =
                spectralData.integration_time + 'ms';
        }

        function fetchData() {
            fetch('/data')
                .then(r => r.json())
                .then(d => { spectralData = d; updateChart(); document.getElementById('status').textContent = ''; })
                .catch(e => { document.getElementById('status').textContent = 'Error: ' + e; });
        }

        function takeMeasurement() {
            document.getElementById('status').textContent = 'Measuring…';
            fetch('/measure')
                .then(r => r.json())
                .then(d => {
                    spectralData = d;
                    updateChart();
                    document.getElementById('status').textContent = 'Measurement complete!';
                    setTimeout(() => { document.getElementById('status').textContent = ''; }, 2000);
                })
                .catch(e => { document.getElementById('status').textContent = 'Error: ' + e; });
        }

        function changeWavelength() {
            fetch('/change_wavelength')
                .then(r => r.json())
                .then(d => { spectralData.selected_index = d.selected_index; updateChart(); })
                .catch(e => { document.getElementById('status').textContent = 'Error: ' + e; });
        }

        function adjustGain() {
            fetch('/adjust_gain')
                .then(r => r.json())
                .then(d => { spectralData.gain = d.gain; updateChart(); })
                .catch(e => { document.getElementById('status').textContent = 'Error: ' + e; });
        }

        function adjustIntegration() {
            fetch('/adjust_integration')
                .then(r => r.json())
                .then(d => { spectralData.integration_time = d.integration_time; updateChart(); })
                .catch(e => { document.getElementById('status').textContent = 'Error: ' + e; });
        }

        function downloadData() {
            const now = new Date();
            const ts  = now.getFullYear() +
                        ('0'+(now.getMonth()+1)).slice(-2) +
                        ('0'+now.getDate()).slice(-2) + '_' +
                        ('0'+now.getHours()).slice(-2) +
                        ('0'+now.getMinutes()).slice(-2) +
                        ('0'+now.getSeconds()).slice(-2);
            const wl  = spectralData.wavelengths[spectralData.selected_index];
            const filename = `${ts}_${wl}nm_G${spectralData.gain}_I${spectralData.integration_time}ms.csv`;

            let content = "Pocket Spectrometer (AS7343)\n";
            content += `Date: ${now.toLocaleString()}\n`;
            content += `Gain: x${spectralData.gain}\n`;
            content += `Integration Time: ${spectralData.integration_time}ms\n`;
            content += `Selected: ${spectralData.names[spectralData.selected_index]} (${wl}nm)\n\n`;
            content += "Wavelength (nm),Channel,Value\n";
            for (let i = 0; i < spectralData.wavelengths.length; i++) {
                content += `${spectralData.wavelengths[i]},${spectralData.names[i]},${spectralData.values[i]}\n`;
            }

            const blob = new Blob([content], { type: 'text/csv' });
            const url  = URL.createObjectURL(blob);
            const a    = document.createElement('a');
            a.href = url; a.download = filename;
            document.body.appendChild(a); a.click();
            document.body.removeChild(a);
            URL.revokeObjectURL(url);
            document.getElementById('status').textContent = 'Saved: ' + filename;
            setTimeout(() => { document.getElementById('status').textContent = ''; }, 3000);
        }

        window.onload = function() {
            fetchData();
            setInterval(fetchData, 2000);
        };
    </script>
</body>
</html>
)rawliteral";

#endif
