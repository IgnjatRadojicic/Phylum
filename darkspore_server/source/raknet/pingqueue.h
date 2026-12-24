#ifndef _RAKNET_PING_QUEUE_HEADER
#define _RAKNET_PING_QUEUE_HEADER

// Include
#include <deque>

// RakNet
namespace RakNet {
	// PingQueue
	// What a client was asked with its pings. It answers each one, in order, while it reads its messages: an
	// answer says it has read all that was sent before. The answer itself carries nothing but its own clock.
	class PingQueue {
		public:
			enum class Question {
				None,
				// Has it loaded the level? Then its player starts.
				LevelLoaded,
				// Has it read the creatures just sent?
				CreaturesRead
			};

			void Ask(Question question);

			// What the answer that just came belongs to. None, if nothing was asked.
			Question TakeAnswer();

			bool IsWaitingFor(Question question) const;

		private:
			std::deque<Question> mAsked;
	};
}

#endif
