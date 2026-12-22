#include "FeedJobs.h"
#include "Net.h"
#include "Config.h"
#include <Arduino.h>
#include <atomic>

static QueueHandle_t s_requests;
static QueueHandle_t s_finished;
static TaskHandle_t s_worker;
static std::atomic<bool> s_paused{false};
static constexpr uint32_t IDLE = UINT32_MAX;
static std::atomic<uint32_t> s_started{IDLE};

bool FeedJobs_Stalled() {
  const uint32_t started = s_started.load();
  return started != IDLE && (uint32_t)(millis() - started) >= WDT_FEED_MAX_MS;
}

void FeedJobs_Worker(void*) {
  FeedJob* previous = nullptr;
  for (;;) {
    // A tile burst may reuse its socket, but it must release TLS memory
    // before another feed runs or when the display stops asking for tiles.
    if (!ulTaskNotifyTake(pdTRUE, previous ? pdMS_TO_TICKS(2000) : portMAX_DELAY)) {
      Net_SessionEnd();
      previous = nullptr;
    }
    FeedJob* job;
    while (!s_paused.load() && xQueueReceive(s_requests, &job, 0) == pdTRUE) {
      if (job != previous) Net_SessionEnd();
      s_started.store(millis());
      job->work();
      s_started.store(IDLE);
      previous = job;
      xQueueSend(s_finished, &job, portMAX_DELAY);
    }
  }
}

void FeedJobs_Begin() {
  constexpr int slots = 12;
  s_requests = xQueueCreate(slots, sizeof(FeedJob*));
  s_finished = xQueueCreate(slots, sizeof(FeedJob*));
  if (s_requests && s_finished &&
      xTaskCreate(FeedJobs_Worker, "feed-jobs", 8192, nullptr, 1, &s_worker) == pdPASS) return;
  s_worker = nullptr;
  if (s_requests) vQueueDelete(s_requests);
  if (s_finished) vQueueDelete(s_finished);
  Serial.println("Feeds: could not start worker");
}

bool FeedJob::submit(void (*run)(), void (*complete)()) {
  if (!s_worker || pending || s_paused.load()) return false;
  work = run;
  publish = complete;
  FeedJob* job = this;
  if (xQueueSend(s_requests, &job, 0) != pdTRUE) return false;
  pending = true;
  xTaskNotifyGive(s_worker);
  return true;
}

void FeedJobs_Publish() {
  if (!s_worker) return;
  FeedJob* job;
  while (xQueueReceive(s_finished, &job, 0) == pdTRUE) {
    job->pending = false;
    job->publish();
  }
}

void FeedJobs_Pause(bool paused) {
  s_paused.store(paused);
  if (!paused && s_worker) xTaskNotifyGive(s_worker);
}
