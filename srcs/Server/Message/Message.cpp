#include <sstream>
#include "Message.hpp"

Message::Message(void) {}

Message::Message(const Message& source)
	: mPrefix(source.mPrefix)
	, mCommand(source.mPrefix)
	, mMessage(source.mMessage)
	, mRawMessage(source.mRawMessage) {}

Message&	Message::operator=(const Message& source)
{
	if (this != &source)
	{
		mPrefix = source.mPrefix;
		mCommand = source.mCommand;
		mMessage = source.mMessage;
		mRawMessage = source.mRawMessage;
	}

	return (*this);
}

Message::~Message(void) {}

int								Message::GetUserId(void) const			{ return (mUserId); }
std::string&					Message::GetPrefix(void)				{ return (mPrefix); }
const std::string&				Message::GetPrefix(void) const			{ return (mPrefix); }
std::string&					Message::GetCommand(void)				{ return (mCommand); }
const std::string&				Message::GetCommand(void) const			{ return (mCommand); }
std::vector<std::string>&		Message::GetParameters(void)			{ return (mParameters); }
const std::vector<std::string>&	Message::GetParameters(void) const		{ return (mParameters); }
std::string&					Message::GetTrailing(void)				{ return (mTrailing); }
const std::string&				Message::GetTrailing(void) const		{ return (mTrailing); }
std::string&					Message::GetMessage(void)				{ return (mMessage); }
const std::string&				Message::GetMessage(void) const			{ return (mMessage); }
std::string&					Message::GetRawMessageData(void)		{ return (mRawMessage); }
const std::string&				Message::GetRawMessageData(void) const	{ return (mRawMessage); }

bool	Message::ParseMessage(int userId, std::string& message)
{
	std::istringstream	iss(message);
	std::string			token;

	mRawMessage = message;
	mUserId = userId;

	if (!message.empty() && message[0] == ':')
	{
		std::getline(iss, mPrefix, ' ');
		mPrefix = mPrefix.substr(1);
	}


	if (!std::getline(iss, mCommand, ' ')
	 || mCommand.empty() || mCommand[0] == ':')
	{
		ClearData();
		return (false);
	}

	std::getline(iss, mMessage);
	std::istringstream	iss2(mMessage);



	while (std::getline(iss2, token, ' '))
	{
		if (!token.empty())
		{
			if (token[0] == ':')
			{
                mTrailing = token;
                if (!iss2.eof()) {
                    std::string remainder;
                    std::getline(iss2, remainder);
                    mTrailing += " " + remainder;
                }
				break;
			}
			else
			{
				mParameters.push_back(token);
			}
		}
	}

	for (std::size_t i = 0; i < mCommand.size(); ++i)
	{
		mCommand[i] = std::toupper(mCommand[i]);
	}

	return (true);
}

void	Message::ClearData(void)
{
	mPrefix.clear();
	mCommand.clear();
	mParameters.clear();
	mTrailing.clear();
	mMessage.clear();
	mRawMessage.clear();
}
