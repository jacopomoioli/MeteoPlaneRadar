#pragma once

// Submit and publish on the UI task. While a job is busy, its request and
// results belong to the worker. The completion queue returns ownership to
// the UI before publish() runs.
class FeedJob {
 public:
  bool submit(void (*work)(), void (*publish)());
  bool busy() const { return pending; }

 private:
  friend void FeedJobs_Publish();
  friend void FeedJobs_Worker(void*);
  bool pending = false;
  void (*work)() = nullptr;
  void (*publish)() = nullptr;
};

void FeedJobs_Begin();
bool FeedJobs_Stalled();
void FeedJobs_Publish();
void FeedJobs_Pause(bool paused);
