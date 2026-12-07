
#include <Arduino.h>
#include <DHT.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

// Mapeamento dos pinos
#define DHTPIN 4
#define DHTTYPE DHT22
#define LED 25

// Temperatura limite para o alerta
#define LIMITE_TEMP 30.0

DHT dht(DHTPIN, DHTTYPE);

// Estrutura dos dados compartilhados
struct Dados {
  float temperatura;
  float umidade;
  bool valido;
  int coreSensor;
};

// Fila de comunicacao entre tarefas
QueueHandle_t filaDados;

// TASK 1 - Leitura do sensor
// Core 0 - Prioridade 1
void vTaskSensor(void *pvParameters) {

  Dados dados;

  while (1) {

    dados.temperatura = dht.readTemperature();
    dados.umidade = dht.readHumidity();

    dados.valido = !isnan(dados.temperatura)
                && !isnan(dados.umidade);

    dados.coreSensor = xPortGetCoreID();

    // Envia os dados para a Task 2
    xQueueOverwrite(filaDados, &dados);

    // Intervalo entre medicoes
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// TASK 2 - Controle e monitoramento
// Core 1 - Prioridade 2
void vTaskControle(void *pvParameters) {

  Dados dados;

  while (1) {

    // Aguarda os dados da Task 1
    if (xQueueReceive(filaDados, &dados,
                      portMAX_DELAY) == pdTRUE) {

      if (dados.valido) {

        // Acionamento do LED
        bool alerta = dados.temperatura >= LIMITE_TEMP;

        digitalWrite(LED, alerta ? HIGH : LOW);

        // Monitor serial
        Serial.println("========================");

        Serial.print("Temperatura: ");
        Serial.print(dados.temperatura);
        Serial.println(" C");

        Serial.print("Umidade: ");
        Serial.print(dados.umidade);
        Serial.println(" %");

        Serial.print("LED: ");
        Serial.println(alerta ? "LIGADO" : "DESLIGADO");

        Serial.print("Situacao: ");
        Serial.println(alerta ? "ALERTA" : "NORMAL");

        Serial.print("Core do sensor: ");
        Serial.println(dados.coreSensor);

        Serial.print("Core do controle: ");
        Serial.println(xPortGetCoreID());

        Serial.println("========================");

      } else {

        digitalWrite(LED, LOW);
        Serial.println("Erro na leitura do DHT22!");

      }
    }
  }
}

void setup() {

  Serial.begin(115200);

  pinMode(LED, OUTPUT);
  digitalWrite(LED, LOW);

  dht.begin();

  // Criacao da fila
  filaDados = xQueueCreate(1, sizeof(Dados));

  if (filaDados == NULL) {
    Serial.println("Erro ao criar a fila!");
    return;
  }

  // Task 1 - Core 0 - Prioridade 1
  xTaskCreatePinnedToCore(
    vTaskSensor,
    "Sensor",
    4096,
    NULL,
    1,
    NULL,
    0
  );

  // Task 2 - Core 1 - Prioridade 2
  xTaskCreatePinnedToCore(
    vTaskControle,
    "Controle",
    4096,
    NULL,
    2,
    NULL,
    1
  );
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
